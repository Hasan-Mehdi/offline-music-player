/* Each theme's power-on (BOOT_MS, while the library loads -- no covers or card fonts yet,
 * only shapes, materials and the built-in fonts) and power-off (BOOT_OFF_MS, from the
 * screen as it was). Sakurai's are boot.c's grooves and app_draw_off's crate; Diorama's door
 * is in th_room.h and th_dio.h. Part of app.c. */

/* ---------------------------------------------------------------- by theme */
typedef void (*boot_fn)(gfx *, uint32_t);
typedef void (*off_fn)(app *, gfx *, uint32_t, const px16 *);
static const boot_fn BOOTS[] = { boot_draw, dio_boot };
static const off_fn OFFS[] = { NULL, dio_off };
