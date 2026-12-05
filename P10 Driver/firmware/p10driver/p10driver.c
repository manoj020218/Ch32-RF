// CH32V006F8P6 P10 driver - main application.
// Shows what the master sends over the link (PROJECT_MASTER.md section 6.2):
//   0x01 PING        0x10 TOKEN      0x11 MESSAGE    0x12 PICTURE   0x13 CLOCK
//   0x14 BRIGHTNESS  0x15 CLEAR      0x16 CONFIG     0x17 IDLE      0x18 PICTURE_MORE
//   0x19 TWO_LINES   0x1A TEST       0x1B RESET
// Address, tiles, brightness and idle mode are kept in flash (settings.c).
// Button D0 held at power-up = factory defaults.
// Not yet: DS1307 RTC (the clock runs from the CPU until power-off). Log: ./build.sh log
// (The earlier display demo is kept in ../p10demo/p10demo.c.txt.)
#include "ch32fun.h"
#include <stdio.h>
#include <string.h>
#include "p10.h"
#include "font.h"
#include "link.h"
#include "settings.h"

#define FW_MAJOR 0
#define FW_MINOR 7
#define FW_PATCH 0   // 0.7.0: power cap (p10_power_tick), default brightness 100 for indoor; 0.6.0: runs after the bootloader (app at 0x1000); 0.5.1 scroll fix, 0.5.2 slower speeds
#define P_LED PC0
#define P_BTN PD0          // to GND when pressed

#define PIC_MAX_TILES 40   // longest picture (scrolls through the display)
#define TEXT_MAX 200

static uint32_t save_at;               // delayed save after BRIGHTNESS / IDLE / CONFIG (0 = none)

enum { M_BLANK, M_TOKEN, M_TEXT, M_PICTURE, M_CLOCK, M_TWO, M_TEST };
static uint8_t mode = M_BLANK;
static uint8_t dirty = 1;              // redraw needed
static uint32_t next_ms;               // next animation step (0 = none)

static char text[TEXT_MAX + 1];        // TOKEN / MESSAGE / TWO_LINES text
static char *line2;                    // TWO_LINES: second line inside text[]
static uint8_t t_sx = 1, t_sy = 1, scrolling, blinks;
static int scroll_x, scroll_x2, step_ms;

static uint8_t pic[PIC_MAX_TILES * 64];  // PICTURE bitmap, app format (1 = on)
static uint8_t pic_tiles, pic_scroll, pic_speed, pic_stay;
static uint16_t pic_have;              // bytes received so far (PICTURE + PICTURE_MORE)
static uint32_t stay_until;            // 0 = forever

static uint32_t clk_epoch, clk_set_ms; // local time = clk_epoch at clk_set_ms
static uint8_t clk_valid, clk_mode;

static uint8_t test_pattern, reset_after_reply;
static int test_step;

// Stack meter: fill the free RAM with a pattern at boot; PING reports how much
// was never touched (should stay well above 100 bytes).
extern uint8_t _ebss[];
static void stack_paint(void)
{
	uint8_t here;
	for (uint8_t *q = _ebss; q < &here - 32; q++) *q = 0xA5;
}
static uint16_t stack_free(void)
{
	uint8_t *q = _ebss;
	while (*q == 0xA5) q++;
	return q - _ebss;
}

static const int speed_px_s[5] = { 6, 10, 15, 22, 30 };   // 0.5.2: half the old speeds (owner: too fast on 1 tile)

static void later(uint32_t ms)         // schedule the next step (never 0)
{
	next_ms = p10_millis() + ms;
	if (!next_ms) next_ms = 1;
}

// ---------- drawing ----------

static int y_for(int sy) { return (P10_H - 7 * sy) / 2; }

static void draw_line(const char *s, int y, int scroll_pos, int sx, int sy)
{
	int w = font_width_xy(s, sx);
	if (w > P10_W) font_text_xy(scroll_pos, y, s, sx, sy);            // too wide: scroll
	else font_text_xy((P10_W - w) / 2, y, s, sx, sy);                  // fits: centred
}

static void draw_text(void)
{
	p10_clear();
	if (scrolling) font_text_xy(scroll_x, y_for(t_sy), text, t_sx, t_sy);
	else {
		int w = font_width_xy(text, t_sx);
		font_text_xy(w <= P10_W ? (P10_W - w) / 2 : 0, y_for(t_sy), text, t_sx, t_sy);
	}
}

// 8 picture pixels starting at source x = s0 (may be negative / past the end -> off).
static uint8_t pic_bits(int y, int s0)
{
	int w = pic_tiles * 32;
	uint8_t v = 0;
	int b = s0 >> 3, sh = s0 & 7;          // floor division, also for negative s0
	for (int k = 0; k < 2; k++, b++) {
		if (b < 0 || b * 8 >= w) continue;
		uint8_t src = pic[(b >> 2) * 64 + y * 4 + (b & 3)];
		v |= k == 0 ? (uint8_t)(src << sh) : (sh ? (uint8_t)(src >> (8 - sh)) : 0);
	}
	return v;
}

static void draw_picture(int x0)       // picture's x = 0 at display x0
{
	for (int y = 0; y < P10_H; y++)
		for (int bx = 0; bx < P10_ROW_BYTES; bx++)
			p10_byte(bx, y, pic_bits(y, bx * 8 - x0));
}

static void days_to_date(uint32_t days, int *d, int *m)
{
	// days since 1970-01-01 -> day / month (civil-from-days)
	uint32_t z = days + 719468, era = z / 146097;
	uint32_t doe = z - era * 146097;
	uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	uint32_t mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
}

static uint32_t clock_now(void) { return clk_epoch + (p10_millis() - clk_set_ms) / 1000; }

static void draw_clock(void)
{
	uint32_t now = clock_now();
	int hh = (now / 3600) % 24, mm = (now / 60) % 60, d, mo;
	days_to_date(now / 86400, &d, &mo);
	char t[6] = { '0' + hh / 10, '0' + hh % 10, (now & 1) ? ' ' : ':', '0' + mm / 10, '0' + mm % 10, 0 };
	char dt[6] = { '0' + d / 10, '0' + d % 10, '-', '0' + mo / 10, '0' + mo % 10, 0 };
	p10_clear();
	if (clk_mode == 2) {
		if (P10_W >= 64) {                           // wide: time and date side by side, tall
			char both[12];
			memcpy(both, t, 5); both[5] = ' '; memcpy(both + 6, dt, 6);
			font_text_xy((P10_W - font_width_xy(both, 1)) / 2, 1, both, 1, 2);
		} else { font_center(0, t, 1); font_center(9, dt, 1); }
	} else {
		const char *s = clk_mode == 1 ? dt : t;
		int sx = font_width_xy(s, 2) <= P10_W ? 2 : 1;
		font_text_xy((P10_W - font_width_xy(s, sx)) / 2, 1, s, sx, 2);
	}
}

static void draw_test(void)
{
	p10_clear();
	switch (test_pattern) {
	case 0: p10_fill(); break;                       // all on
	case 1:                                          // checkerboard
		for (int y = 0; y < P10_H; y++)
			for (int bx = 0; bx < P10_ROW_BYTES; bx++) p10_byte(bx, y, (y & 1) ? 0x55 : 0xAA);
		break;
	case 2:                                          // tile numbers: box + number per tile
		for (int t = 0; t < p10_tiles; t++) {
			int x0 = t * 32;
			for (int x = 0; x < 32; x++) { p10_pixel(x0 + x, 0, 1); p10_pixel(x0 + x, 15, 1); }
			for (int y = 0; y < 16; y++) { p10_pixel(x0, y, 1); p10_pixel(x0 + 31, y, 1); }
			char n[4];
			snprintf(n, sizeof n, "%d", t + 1);
			font_text(x0 + (32 - font_width(n, 1)) / 2, 4, n, 1);
		}
		break;
	case 3:                                          // one column walking left to right
		for (int y = 0; y < P10_H; y++) p10_pixel(test_step, y, 1);
		if (++test_step >= P10_W) test_step = 0;
		later(40);
		break;
	}
}

static void go_idle(void)
{
	stay_until = 0;
	if (cfg.idle_mode == 2) return;                  // keep the last content
	mode = (cfg.idle_mode == 1 && clk_valid) ? M_CLOCK : M_BLANK;
	dirty = 1;
}

static void screen_tick(void)
{
	uint32_t now = p10_millis();
	if (stay_until && (int32_t)(now - stay_until) >= 0) go_idle();
	if (!dirty && !(next_ms && (int32_t)(now - next_ms) >= 0)) return;
	int full = dirty;                                // new content: draw everything once
	dirty = 0;
	next_ms = 0;

	switch (mode) {
	case M_BLANK: p10_clear(); break;
	case M_TOKEN:
		draw_text();
		if (blinks) {                                // blink 3x: off/on every 300 ms
			if (blinks & 1) p10_clear();
			blinks--;
			later(300);
		}
		break;
	case M_TEXT:
		if (full || !scrolling) draw_text();
		else {                                       // scroll step: shift 1 px, add the new column
			if (--scroll_x < -font_width_xy(text, t_sx)) scroll_x = P10_W;
			p10_shift_left(0, P10_H - 1);
			font_text_xy(scroll_x, y_for(t_sy), text, t_sx, t_sy);
		}
		if (scrolling) later(step_ms);
		break;
	case M_TWO: {
		int w1 = font_width_xy(text, 1), w2 = font_width_xy(line2, 1);
		if (full) {
			p10_clear();
			draw_line(text, 0, scroll_x, 1, 1);
			draw_line(line2, 9, scroll_x2, 1, 1);
		} else {                                     // shift only the line(s) that scroll
			if (w1 > P10_W) {
				if (--scroll_x < -w1) scroll_x = P10_W;
				p10_shift_left(0, 7);
				font_text_xy(scroll_x, 0, text, 1, 1);
			}
			if (w2 > P10_W) {
				if (--scroll_x2 < -w2) scroll_x2 = P10_W;
				p10_shift_left(9, 15);
				font_text_xy(scroll_x2, 9, line2, 1, 1);
			}
		}
		if (w1 > P10_W || w2 > P10_W) later(step_ms);
		break;
	}
	case M_PICTURE: {
		int w = pic_tiles * 32;
		draw_picture(pic_scroll ? scroll_x : (w < P10_W ? (P10_W - w) / 2 : 0));
		if (pic_scroll) {
			if (--scroll_x < -w) scroll_x = P10_W;
			later(step_ms);
		}
		break;
	}
	case M_CLOCK:
		draw_clock();
		later(1000 - (now - clk_set_ms) % 1000);    // redraw on the next second
		break;
	case M_TEST: draw_test(); break;
	}
	p10_show();
}

// ---------- commands ----------

static void set_text(const uint8_t *p, uint16_t n)
{
	if (n > TEXT_MAX) n = TEXT_MAX;
	memcpy(text, p, n);
	text[n] = 0;
}

static void show_now(uint8_t m)
{
	mode = m;
	stay_until = 0;
	dirty = 1;
}

static int speed_ok(uint8_t s) { return s >= 1 && s <= 5; }

static void picture_start(void)        // all bytes are in: show it
{
	scroll_x = P10_W;
	step_ms = 1000 / speed_px_s[pic_speed - 1];
	show_now(M_PICTURE);
	if (pic_stay) { stay_until = p10_millis() + pic_stay * 1000u; if (!stay_until) stay_until = 1; }
}

static uint8_t on_command(uint8_t cmd, const uint8_t *p, uint16_t len, uint8_t *r, uint16_t *rlen)
{
	printf("cmd 0x%02x len %u\n", cmd, len);
	switch (cmd) {
	case 0x01: {                                     // PING
		uint32_t up = p10_millis() / 1000;
		const link_stats_t *s = link_stats();
		uint8_t d[] = { FW_MAJOR, FW_MINOR, FW_PATCH, cfg.tiles,
		                (uint8_t)up, (uint8_t)(up >> 8), (uint8_t)(up >> 16), (uint8_t)(up >> 24),
		                (uint8_t)((clk_valid ? 1 : 0) | (p10_double_buffered() ? 2 : 0)),   // bit1: two copies
		                (uint8_t)s->ok, (uint8_t)(s->ok >> 8),
		                (uint8_t)s->crc_err, (uint8_t)(s->crc_err >> 8),
		                (uint8_t)p10_isr_max_us(), (uint8_t)(p10_isr_max_us() >> 8),
		                (uint8_t)s->overrun, (uint8_t)(s->overrun >> 8),
		                (uint8_t)s->timeout, (uint8_t)(s->timeout >> 8),
		                P10_MAX_TILES, cfg.brightness, cfg.idle_mode, cfg.address,
		                PIC_MAX_TILES, (uint8_t)LINK_MAX_PAYLOAD, (uint8_t)(LINK_MAX_PAYLOAD >> 8),
		                (uint8_t)stack_free(), (uint8_t)(stack_free() >> 8) };
		memcpy(r, d, sizeof d);
		*rlen = sizeof d;
		return 0;
	}
	case 0x10:                                       // TOKEN flags text
		if (len < 2 || len > 17) return 1;
		set_text(p + 1, len - 1);
		// biggest font that fits: 10x14, tall 5x14, then 5x7
		t_sx = 2; t_sy = 2;
		if (font_width_xy(text, 2) > P10_W) t_sx = 1;
		if (font_width_xy(text, 1) > P10_W) t_sy = 1;
		scrolling = 0;
		blinks = (p[0] & 1) ? 6 : 0;
		show_now(M_TOKEN);
		return 0;
	case 0x11:                                       // MESSAGE scroll speed size text
		if (len < 4 || !speed_ok(p[1]) || p[2] < 1 || p[2] > 3) return 1;
		set_text(p + 3, len - 3);
		t_sx = p[2] == 3 ? 2 : 1;
		t_sy = p[2] == 1 ? 1 : 2;
		scrolling = p[0] ? 1 : 0;
		scroll_x = P10_W;
		step_ms = 1000 / speed_px_s[p[1] - 1];
		show_now(M_TEXT);
		return 0;
	case 0x12: {                                     // PICTURE tiles scroll speed stay bitmap...
		if (len < 4) return 1;
		uint16_t n = p[0], total = n * 64, got = len - 4;
		if (n < 1 || n > PIC_MAX_TILES || !speed_ok(p[2]) || got > total) return 1;
		if (mode == M_PICTURE) show_now(M_BLANK);    // old picture is being overwritten
		pic_tiles = n; pic_scroll = p[1] ? 1 : 0; pic_speed = p[2]; pic_stay = p[3];
		memcpy(pic, p + 4, got);
		pic_have = got;
		if (pic_have == total) picture_start();      // else wait for PICTURE_MORE
		return 0;
	}
	case 0x18: {                                     // PICTURE_MORE offset_u16 data...
		if (len < 3) return 1;
		if (!pic_tiles) return 3;                    // no PICTURE started: send PICTURE first
		uint16_t off = p[0] | p[1] << 8, n = len - 2, total = pic_tiles * 64;
		if (off != pic_have || off + n > total) return 3;   // 3 = out of order: resend from PICTURE
		memcpy(pic + off, p + 2, n);
		pic_have += n;
		if (pic_have == total) picture_start();
		r[0] = (uint8_t)pic_have; r[1] = (uint8_t)(pic_have >> 8);
		*rlen = 2;
		return 0;
	}
	case 0x13: {                                     // CLOCK epoch tz_min mode
		if (len != 7 || p[6] > 2) return 1;
		uint32_t e = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
		int16_t tz = (int16_t)(p[4] | p[5] << 8);
		clk_epoch = e + tz * 60;
		clk_set_ms = p10_millis();
		clk_valid = 1;
		clk_mode = p[6];
		show_now(M_CLOCK);
		return 0;
	}
	case 0x14:                                       // BRIGHTNESS
		if (len != 1) return 1;
		p10_brightness(p[0]);
		cfg.brightness = p[0];
		save_at = p10_millis() + 2000;               // save once the changes stop
		return 0;
	case 0x15:                                       // CLEAR
		show_now(M_BLANK);
		return 0;
	case 0x16:                                       // CONFIG tiles new_address
		if (len != 2 || p[0] < 1 || p[0] > P10_MAX_TILES || p[1] > 247) return 1;
		if (p[0] != cfg.tiles) { cfg.tiles = p[0]; p10_set_tiles(cfg.tiles); dirty = 1; }
		if (p[1]) { cfg.address = p[1]; link_set_address(cfg.address); }
		save_at = p10_millis() + 50;                 // after the reply has gone out
		r[0] = 1;                                    // 1 = will be saved in flash
		*rlen = 1;
		return 0;
	case 0x17:                                       // IDLE mode
		if (len != 1 || p[0] > 2) return 1;
		cfg.idle_mode = p[0];
		save_at = p10_millis() + 2000;
		return 0;
	case 0x19: {                                     // TWO_LINES speed "top\nbottom"
		if (len < 2 || !speed_ok(p[0])) return 1;
		set_text(p + 1, len - 1);
		char *nl = strchr(text, '\n');
		if (!nl) return 1;
		*nl = 0;
		line2 = nl + 1;
		scroll_x = scroll_x2 = P10_W;
		step_ms = 1000 / speed_px_s[p[0] - 1];
		show_now(M_TWO);
		return 0;
	}
	case 0x1A:                                       // TEST pattern
		if (len != 1 || p[0] > 3) return 1;
		test_pattern = p[0];
		test_step = 0;
		show_now(M_TEST);
		return 0;
	case 0x1B:                                       // RESET 0 = reboot, 1 = factory defaults
		if (len != 1 || p[0] > 1) return 1;
		if (p[0] == 1) { settings_defaults(); settings_save(); }
		save_at = 0;
		r[0] = p[0];
		*rlen = 1;
		reset_after_reply = 1;
		return 0;
	}
	return 2;                                        // unknown command
}

int main(void)
{
	SystemInit();
	stack_paint();
	funGpioInitAll();
	funPinMode(P_LED, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
	funPinMode(P_BTN, GPIO_CNF_IN_PUPD);
	funDigitalWrite(P_BTN, 1);                       // pull-up
	int loaded = settings_load();
	Delay_Ms(20);
	int factory = !funDigitalRead(P_BTN);
	if (factory) settings_defaults();

	p10_init(cfg.tiles);
	p10_brightness(cfg.brightness);
	link_init(cfg.address, on_command);
	printf("P10 driver %d.%d.%d, address %d, %d tile(s), brightness %d, settings %s\n",
	       FW_MAJOR, FW_MINOR, FW_PATCH, cfg.address, cfg.tiles, cfg.brightness,
	       factory ? "FACTORY RESET" : loaded ? "from flash" : "defaults");
	if (factory) {
		int ok = settings_save();
		p10_clear(); font_center(4, ok ? "RESET" : "ERROR", 1); p10_show();
		printf("factory reset %s\n", ok ? "saved" : "FAILED");
		while (!funDigitalRead(P_BTN)) {}            // wait for release
		p10_delay(1000);
	}

	// Boot screen: own address for 2 s (handy when installing several boards).
	snprintf(text, sizeof text, "ID %d", cfg.address);
	t_sx = t_sy = 1;
	scrolling = 0;
	show_now(M_TEXT);
	stay_until = p10_millis() + 2000;

	uint32_t led_next = 0, power_next = 0;
	for (;;) {
		link_poll();
		if ((int32_t)(p10_millis() - power_next) >= 0) {   // power cap: dim a mostly-lit screen
			power_next = p10_millis() + 20;
			p10_power_tick();
		}
		if (reset_after_reply) { p10_delay(20); NVIC_SystemReset(); }
		screen_tick();
		// Flash writing stops the chip for ~6 ms and bytes arriving then are lost,
		// so only save when the line has been quiet for 300 ms.
		if (save_at && (int32_t)(p10_millis() - save_at) >= 0 && link_quiet_ms() > 300) {
			save_at = 0;
			printf("settings saved: %s\n", settings_save() ? "ok" : "FAILED");
		}
		if ((int32_t)(p10_millis() - led_next) >= 0) {   // 1 Hz heartbeat
			led_next += 500;
			funDigitalWrite(P_LED, !funDigitalRead(P_LED));
		}
	}
}
