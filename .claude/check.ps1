# Fast checks for Coda. A Claude Code hook runs this after a turn that changed files.
# Exit 0 means everything passed; any other exit code means something failed, and the
# output above it says what.
#
# What runs (about 10 seconds on this PC, with a hard stop at 85 seconds):
#   1. pytest on tests/ with the project's .venv Python, run on a temporary copy of
#      scripts/ and tests/. The copy has no data/ folder (the real one is a junction to
#      drive E:), so no test can read or write the real library. The GPU tests in
#      test_hum_search.py are skipped (cupy is blocked and no CUDA device is visible), the
#      three data-backed tests in test_pipeline.py skip themselves, and the HTTP proxy
#      points at a closed local port, so a stray web request fails instead of going out.
#   2. The Svelte web player builds (vite build into a temporary folder; web/dist is not
#      touched, so a running player keeps serving what it had).
#   3. The device code compiles for the PC (firmware core, ui and host platform, the same
#      files and warnings as firmware/host/build_coda.ps1, with zig from the .venv), and
#      the one C test that needs no device pack runs (test_pyrand: C random == CPython).
# Not covered: the GPU tests, the C tests that need a device pack (test_brain,
# test_engine3, test_pack, test_radio, test_wheel and the parity scripts in
# firmware/tools), the Rockbox build, and anything on the H2 itself.
#
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File .claude\check.ps1
#   -ExtraTests <file or folder>  also runs these pytest files (for example a throwaway
#                                 failing test, to see that a failure is caught)

param([string[]]$ExtraTests = @())

$repo = Split-Path -Parent $PSScriptRoot
$py = Join-Path $repo '.venv\Scripts\python.exe'
$work = Join-Path $env:TEMP ('coda-check-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$box = Join-Path $work 'repo'
$budget = 85
$clock = [Diagnostics.Stopwatch]::StartNew()
$failed = New-Object System.Collections.Generic.List[string]

function Join-Args([string[]]$list) {
    ($list | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }) -join ' '
}

# Runs one step with its output in files and stops it at its time limit. Its output is
# printed when it fails; on success only with -Show (all of it) or -Summary (last line).
function Invoke-Step([string]$name, [string]$exe, [string[]]$argList, [string]$cwd, [int]$limit,
                     [switch]$Show, [switch]$Summary) {
    $left = [int]($budget - $clock.Elapsed.TotalSeconds)
    if ($left -lt $limit) { $limit = $left }
    if ($limit -le 0) {
        $failed.Add($name)
        Write-Output "FAIL  $($name): not started, the $budget s budget was used up"
        return
    }
    $out = Join-Path $work "$name.out"
    $err = Join-Path $work "$name.err"
    $start = @{ FilePath = $exe; WorkingDirectory = $cwd; NoNewWindow = $true; PassThru = $true
                RedirectStandardOutput = $out; RedirectStandardError = $err }
    if ($argList.Count) { $start.ArgumentList = Join-Args $argList }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process @start
    $null = $p.Handle   # keeps ExitCode readable after the process ends
    if ($p.WaitForExit($limit * 1000)) { $code = $p.ExitCode } else {
        Start-Process -FilePath taskkill.exe -ArgumentList "/T /F /PID $($p.Id)" -NoNewWindow -Wait `
            -RedirectStandardOutput (Join-Path $work 'kill.out') -RedirectStandardError (Join-Path $work 'kill.err')
        $code = "stopped after $limit s, it was still running"
    }
    $text = @(Get-Content $out, $err -Encoding UTF8 -ErrorAction SilentlyContinue) -join "`n"
    $text = $text.Replace($box, $repo)   # failures point at the real files, not the copy
    $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
    if ($code -eq 0) {
        Write-Output "ok    $name ($secs s)"
        if ($Show -and $text.Trim()) { Write-Output $text.TrimEnd() }
        if ($Summary -and $text.Trim()) { Write-Output ('      ' + ($text.Trim() -split "`n")[-1].Trim()) }
    } else {
        $failed.Add($name)
        $why = if ($code -is [string]) { $code } else { "exit $code" }
        Write-Output "FAIL  $name ($why, $secs s)"
        $lines = $text.TrimEnd() -split "`n"
        if ($lines.Count -gt 200) { $lines = @("... ($($lines.Count - 200) earlier lines cut)") + $lines[-200..-1] }
        Write-Output ($lines -join "`n")
    }
}

try {
    New-Item -ItemType Directory -Force $box | Out-Null
    if (-not (Test-Path $py)) { throw "no .venv Python at $py" }

    # 1. pytest on a copy without data/. /XJ skips junctions, so nothing on E: is followed.
    foreach ($d in 'scripts', 'tests') {
        robocopy (Join-Path $repo $d) (Join-Path $box $d) /E /XJ /XD __pycache__ /R:0 /W:0 /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "could not copy $d to $box (robocopy $LASTEXITCODE)" }
    }
    foreach ($f in 'pytest.ini', 'conftest.py', 'pyproject.toml', 'setup.cfg', 'tox.ini') {
        if (Test-Path (Join-Path $repo $f)) { Copy-Item (Join-Path $repo $f) $box }
    }
    Set-Content (Join-Path $work 'run_pytest.py') -Encoding ASCII -Value @(
        'import sys',
        'sys.modules["cupy"] = None   # no GPU work: test_hum_search.py skips its GPU tests',
        'import pytest',
        'sys.exit(pytest.main(sys.argv[1:]))')
    $env:PYTHONUTF8 = '1'
    $env:PYTHONDONTWRITEBYTECODE = '1'
    $env:CUDA_VISIBLE_DEVICES = '-1'
    foreach ($v in 'HTTP_PROXY', 'HTTPS_PROXY', 'ALL_PROXY') { Set-Item "env:$v" 'http://127.0.0.1:9' }
    foreach ($v in 'NO_PROXY', 'PYTHONPATH', 'PLAYER_DB') { Remove-Item "env:$v" -ErrorAction SilentlyContinue }
    $extra = @($ExtraTests | ForEach-Object { (Resolve-Path $_).Path })
    # faulthandler prints where a test is stuck before the 60 s stop
    Invoke-Step 'pytest' $py (@((Join-Path $work 'run_pytest.py'), '-q', '-rfE', '--tb=short', '--color=no',
        '-o', 'faulthandler_timeout=40', '-p', 'no:cacheprovider', '--basetemp', (Join-Path $work 'tmp'), 'tests') + $extra) $box 60 -Summary

    # 2. the web player builds (native config loader: nothing is written under web/)
    $vite = Join-Path $repo 'web\node_modules\vite\bin\vite.js'
    $node = Get-Command node.exe -ErrorAction SilentlyContinue
    if ($node -and (Test-Path $vite)) {
        Invoke-Step 'web-build' $node.Source @($vite, 'build', '--outDir', (Join-Path $work 'dist'), '--emptyOutDir',
            '--configLoader', 'native', '--logLevel', 'error') (Join-Path $repo 'web') 25
    } else { Write-Output 'skip  web-build (node or web\node_modules is missing; run npm install in web\)' }

    # 3. the device code compiles for the PC, and test_pyrand runs
    $fw = Join-Path $repo 'firmware'
    $inc = @('-I', "$fw\core", '-I', "$fw\ui", '-I', "$fw\plat\host")
    $core = @(Get-ChildItem "$fw\core\*.c" | ForEach-Object FullName)
    $ui = @(Get-ChildItem "$fw\ui\*.c" | ForEach-Object FullName) + "$fw\plat\host\plat_host.c" + "$fw\host\coda_shots.c"
    Invoke-Step 'firmware-build' $py (@('-m', 'ziglang', 'cc', '-O0', '-std=c11', '-Wall', '-Wextra', '-Wno-unused-parameter') +
        $inc + $core + $ui + @('-o', (Join-Path $work 'coda_shots.exe'))) $repo 30 -Show
    Invoke-Step 'firmware-pyrand-build' $py (@('-m', 'ziglang', 'cc', '-O0', '-std=c11', '-Wall', '-I', "$fw\core") +
        $core + @("$fw\host\test_pyrand.c", '-o', (Join-Path $work 'test_pyrand.exe'))) $repo 20 -Show
    if (Test-Path (Join-Path $work 'test_pyrand.exe')) {
        Invoke-Step 'firmware-test_pyrand' (Join-Path $work 'test_pyrand.exe') @() $work 10
    }
} catch {
    $failed.Add('setup')
    Write-Output "FAIL  setup: $($_.Exception.Message)"
} finally {
    Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
}

$total = [math]::Round($clock.Elapsed.TotalSeconds, 1)
if ($failed.Count) {
    Write-Output "check.ps1: FAILED ($($failed -join ', ')) in $total s"
    exit 1
}
Write-Output "check.ps1: all passed in $total s"
exit 0
