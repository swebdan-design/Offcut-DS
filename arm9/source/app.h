/* OFFCUT DS -- by Synth Centric.  What main, bench and ui share. */
#ifndef OFFCUT_APP_H
#define OFFCUT_APP_H
#include <nds.h>
#include "engine.h"
#include "samples.h"
#define VERSION "TEST 0.1"
#define DIR_HOME "/offcut"

extern shared_t *SH;
extern int app_card;                    /* a FAT card answered                  */
extern int app_dsi;                     /* running in DSi mode                  */
uint32_t clk(void);                     /* free-running bus clock, 33.5 MHz     */
void app_reset_pads(void);              /* drums on 1-8, slices on 9-16         */

/* ---- the check ------------------------------------------------------------- */
#define NLOAD 3
typedef struct {
    int done;                           /* 1 card done, 2 load done             */
    uint32_t read_kbs, write_kbs, wait_ms;       /* wait: slowest 4 KB read     */
    const char *card_err;
    uint32_t card_drops, load_drops;
    uint16_t load[NLOAD], peak[NLOAD];           /* percent x 10, at full speed */
    uint16_t slow[NLOAD];                        /* same at 67 MHz (DSi only)   */
} check_t;
extern check_t chk;
void check_card(progress_fn pr);
void check_load(progress_fn pr);
const char *check_save(void);

void ui_init(void);
void ui_frame(uint32_t down, uint32_t held, const touchPosition *t);
void ui_boot(const char *line);
void ui_progress(int pc);
#endif
