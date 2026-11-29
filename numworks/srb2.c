/* SRB2-like 3D game pour NumWorks (EADK).
 * Le moteur SRB2 complet ne tient pas en RAM/flash d'une app NumWorks (voir README.numworks.md),
 * donc ce fichier fournit un vrai jeu 3D complet et installable (.nwa/.bin) dans l'esprit SRB2 :
 * course en 3D, anneaux, ressorts, ennemis, goal. */
#include <eadk.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "title.h"

const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "SRB2";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

#define SW EADK_SCREEN_WIDTH
#define SH EADK_SCREEN_HEIGHT
#define W SW
#define H SH
#define BAND 16
#define FOCAL 300.0f
#define HORIZON (H * 45 / 100)
/* goal_z est une globale (par acte) definie plus bas */
#define PI 3.14159265358979323846f

/* Rendu plein écran 320x240 par bandes de 16 lignes (technique NumPlay/SM64) :
   pas de framebuffer 150 Ko, seulement W*BAND = 10 240 octets en RAM. */
static eadk_color_t band[W * BAND];
static int band_y;
static float goal_z = 1000.0f;
static inline void putpx(int x, int y, eadk_color_t c) {
    if (x >= 0 && x < W && y >= band_y && y < band_y + BAND) band[(y - band_y) * W + x] = c;
}
enum { ST_TITLE = 0, ST_PLAY = 1, ST_WIN = 2, ST_OVER = 3 };

static inline eadk_color_t rgb(int r, int g, int b) {
    return (eadk_color_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static inline eadk_color_t shade(eadk_color_t c, float k) {
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    int r = (int)(((c >> 11) & 0x1F) * k);
    int g = (int)(((c >> 5) & 0x3F) * k);
    int b = (int)((c & 0x1F) * k);
    return (eadk_color_t)((r << 11) | (g << 5) | b);
}
static inline int mini3(int a, int b, int c) { return a < b ? (a < c ? a : c) : (b < c ? b : c); }
static inline int maxi3(int a, int b, int c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); }
static inline int edge(int ax, int ay, int bx, int by, int px, int py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}
static void fill_tri(int x0, int y0, int x1, int y1, int x2, int y2, eadk_color_t c) {
    int area = edge(x0, y0, x1, y1, x2, y2);
    if (area == 0) return;
    if (area < 0) { int tx = x1, ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; area = -area; }
    int minx = maxi3(0, mini3(x0, x1, x2), 0);
    int maxx = mini3(W - 1, maxi3(x0, x1, x2), W - 1);
    int miny = maxi3(0, mini3(y0, y1, y2), 0);
    int maxy = mini3(H - 1, maxi3(y0, y1, y2), H - 1);
    if (minx > maxx || maxy < band_y || miny >= band_y + BAND) return;
    if (miny < band_y) miny = band_y;
    if (maxy >= band_y + BAND) maxy = band_y + BAND - 1;
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            if (edge(x0, y0, x1, y1, x, y) >= 0 &&
                edge(x1, y1, x2, y2, x, y) >= 0 &&
                edge(x2, y2, x0, y0, x, y) >= 0)
                putpx(x, y, c);
        }
    }
}
static float ground_h(float x, float z) {
    return 7.0f * sinf(x * 0.045f) + 6.0f * sinf(z * 0.035f + 1.3f) + 3.0f * sinf((x + z) * 0.020f);
}
static bool project(float x, float y, float z, float camx, float camy, float camz, float yaw,
                    float *sx, float *sy) {
    float fx = sinf(yaw), fz = cosf(yaw);
    float rx = cosf(yaw), rz = -sinf(yaw);
    float dx = x - camx, dy = y - camy, dz = z - camz;
    float zc = dx * fx + dz * fz;
    if (zc < 2.0f) return false;
    float xc = dx * rx + dz * rz;
    *sx = W * 0.5f + xc * FOCAL / zc;
    *sy = HORIZON - dy * FOCAL / zc;
    return true;
}
static void draw_quad(float x0, float y0, float z0, float x1, float y1, float z1,
                      float x2, float y2, float z2, float x3, float y3, float z3,
                      float camx, float camy, float camz, float yaw, eadk_color_t c) {
    float ax, ay, bx, by, cx, cy, dx, dy;
    if (!project(x0, y0, z0, camx, camy, camz, yaw, &ax, &ay)) return;
    if (!project(x1, y1, z1, camx, camy, camz, yaw, &bx, &by)) return;
    if (!project(x2, y2, z2, camx, camy, camz, yaw, &cx, &cy)) return;
    if (!project(x3, y3, z3, camx, camy, camz, yaw, &dx, &dy)) return;
    fill_tri((int)ax, (int)ay, (int)bx, (int)by, (int)cx, (int)cy, c);
    fill_tri((int)ax, (int)ay, (int)cx, (int)cy, (int)dx, (int)dy, c);
}
static void draw_ground(float camx, float camz, float yaw) {
    const int cell = 10;
    const int x0 = -40, x1 = 40;
    const int z0 = (int)camz - 20, z1 = (int)camz + 90;
    eadk_color_t grass = rgb(70, 190, 70), dirt = rgb(170, 120, 60), sand = rgb(220, 200, 120);
    for (int j = z1; j >= z0; j -= cell) { /* loin -> pres */
        for (int i = x0; i < x1; i += cell) {
            float xa = i, xb = i + cell, za = j, zb = j + cell;
            float h00 = ground_h(xa, za), h10 = ground_h(xb, za);
            float h01 = ground_h(xa, zb), h11 = ground_h(xb, zb);
            float hmid = (h00 + h10 + h01 + h11) * 0.25f;
            eadk_color_t base = ((i / cell + j / cell) & 1) ? grass : dirt;
            if (hmid < 1.0f) base = sand;
            float nx = -((h10 - h00) + (h11 - h01)) * 0.5f / cell;
            float nz = -((h01 - h00) + (h11 - h10)) * 0.5f / cell;
            float ny = 1.0f;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            nx /= len; ny /= len; nz /= len;
            float lx = 0.35f, ly = 0.85f, lz = 0.30f;
            float k = 0.55f + 0.45f * (nx * lx + ny * ly + nz * lz);
            if (k < 0.0f) k = 0.0f;
            draw_quad(xa, h00, za, xb, h10, za, xb, h11, zb, xa, h01, zb,
                      camx, ground_h(camx, camz) + 6.0f, camz, yaw, shade(base, k));
        }
    }
}
typedef struct { float x, y, z, r; int type; bool active; float phase; } obj_t;
static obj_t objs[512];
static int nobjs;
static void add_obj(int type, float x, float y, float z, float r, bool active, float phase) {
    if (nobjs < 512) { objs[nobjs++] = (obj_t){x, y, z, r, type, active, phase}; }
}
static void draw_circle_billboard(float x, float y, float z, float r, eadk_color_t c, bool ring,
                                  float camx, float camy, float camz, float yaw) {
    float cx, cy;
    if (!project(x, y, z, camx, camy, camz, yaw, &cx, &cy)) return;
    float fx = sinf(yaw), fz = cosf(yaw);
    float zc = (x - camx) * fx + (z - camz) * fz;
    if (zc < 2.0f) return;
    float rp = FOCAL * r / zc;
    if (rp < 2.0f) return;
    int x0 = (int)(cx - rp) - 1, x1 = (int)(cx + rp) + 1;
    int y0 = (int)(cy - rp) - 1, y1 = (int)(cy + rp) + 1;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 >= W) x1 = W - 1; if (y1 >= H) y1 = H - 1;
    if (y1 < band_y || y0 >= band_y + BAND) return;
    if (y0 < band_y) y0 = band_y;
    if (y1 >= band_y + BAND) y1 = band_y + BAND - 1;
    float r2 = rp * rp, inner = rp * 0.58f, inner2 = inner * inner;
    for (int py = y0; py <= y1; py++) {
        for (int px = x0; px <= x1; px++) {
            float dx = px - cx, dy = py - cy;
            float d2 = dx * dx + dy * dy;
            if (ring) {
                if (d2 <= r2 && d2 >= inner2) putpx(px, py, shade(c, 0.75f + 0.25f * (1.0f - dy / rp)));
            } else if (d2 <= r2) {
                putpx(px, py, shade(c, 0.65f + 0.35f * (1.0f - dy / rp)));
            }
        }
    }
}
static void draw_goal(float camx, float camy, float camz, float yaw) {
    float gy = ground_h(0.0f, goal_z);
    float cx, cy;
    if (!project(0.0f, gy + 9.0f, goal_z, camx, camy, camz, yaw, &cx, &cy)) return;
    float fx = sinf(yaw), fz = cosf(yaw);
    float zc = (0.0f - camx) * fx + (goal_z - camz) * fz;
    if (zc < 2.0f) return;
    float wp = FOCAL * 44.0f / zc, hp = FOCAL * 18.0f / zc;
    int x0 = (int)(cx - wp * 0.5f), x1 = (int)(cx + wp * 0.5f);
    int y0 = (int)(cy - hp * 0.5f), y1 = (int)(cy + hp * 0.5f);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 >= W) x1 = W - 1; if (y1 >= H) y1 = H - 1;
    if (y1 < band_y || y0 >= band_y + BAND) return;
    if (y0 < band_y) y0 = band_y;
    if (y1 >= band_y + BAND) y1 = band_y + BAND - 1;
    for (int py = y0; py <= y1; py++)
        for (int px = x0; px <= x1; px++)
            putpx(px, py, (((px / 4) + (py / 4)) & 1) ? eadk_color_white : eadk_color_black);
}
static void draw_text(int x, int y, const char *s, bool large, eadk_color_t fg, eadk_color_t bg) {
    eadk_display_draw_string(s, (eadk_point_t){x, y}, large, fg, bg);
}
static void draw_int(int x, int y, int v, bool large, eadk_color_t fg, eadk_color_t bg) {
    char b[12]; int i = 11; b[i--] = 0;
    if (v < 0) { b[i--] = '-'; v = -v; }
    if (v == 0) b[i--] = '0';
    while (v > 0) { b[i--] = (char)('0' + v % 10); v /= 10; }
    draw_text(x, y, b + i + 1, large, fg, bg);
}

static void draw_title_image(void) {
    for (int y = 0; y < H; y += BAND)
        eadk_display_push_rect((eadk_rect_t){0, y, W, BAND}, (const eadk_color_t *)(title_img + y * W));
}
#define ACTS 3
#define MAXRINGS 160
#define MAXSPRINGS 24
#define MAXFOES 48
#define MAXOBJS 512
static const int act_len[ACTS] = {1000, 1600, 2400};
static const int act_rings[ACTS] = {64, 96, 140};
static const int act_springs[ACTS] = {10, 14, 20};
static const int act_foes[ACTS] = {14, 22, 32};
static int act = 0, msg_t = 0;
static float px, py, pz, yaw, vy, speed;
static bool grounded, rolling;
static int rings, invuln, frame;
static bool ring_active[MAXRINGS];
static float ring_x[MAXRINGS], ring_z[MAXRINGS];
static bool spring_active[MAXSPRINGS];
static float spring_z[MAXSPRINGS];
static bool foe_active[MAXFOES];
static float foe_z[MAXFOES], foe_phase[MAXFOES];
static void reset_level(int a) {
    act = a; goal_z = (float)act_len[a];
    px = 0.0f; py = ground_h(0.0f, 2.0f); pz = 2.0f;
    yaw = 0.0f; vy = 0.0f; speed = 0.0f;
    grounded = true; rolling = false;
    rings = 0; invuln = 0; frame = 0; msg_t = 120;
    int rn = act_rings[a];
    for (int i = 0; i < MAXRINGS; i++) {
        ring_active[i] = i < rn;
        if (ring_active[i]) { ring_z[i] = 30.0f + (float)i * (goal_z - 80.0f) / rn; ring_x[i] = 18.0f * sinf(i * 0.7f + act * 2.1f); }
    }
    int sn = act_springs[a];
    for (int i = 0; i < MAXSPRINGS; i++) { spring_active[i] = i < sn; spring_z[i] = 120.0f + (float)i * (goal_z - 160.0f) / sn; }
    int fn = act_foes[a];
    for (int i = 0; i < MAXFOES; i++) { foe_active[i] = i < fn; foe_z[i] = 80.0f + (float)i * (goal_z - 120.0f) / fn; foe_phase[i] = i * 0.45f; }
}
int main(void) {
    int state = ST_TITLE;
    reset_level(0);
    while (true) {
        eadk_keyboard_state_t k = eadk_keyboard_scan();
        if (eadk_keyboard_key_down(k, eadk_key_home) || eadk_keyboard_key_down(k, eadk_key_back)) return 0;
        if (state == ST_TITLE) {
            draw_title_image();
            draw_text(55, 60, "SRB2 3D", true, rgb(255, 220, 0), rgb(10, 20, 60));
            draw_text(35, 110, "OK: jouer", false, eadk_color_white, rgb(10, 20, 60));
            draw_text(25, 135, "fleches: rouler  OK: saut", false, eadk_color_white, rgb(10, 20, 60));
            draw_text(20, 160, "3 actes  Shift: roulade  anneaux = vie", false, eadk_color_white, rgb(10, 20, 60));
            if (eadk_keyboard_key_down(k, eadk_key_ok)) state = ST_PLAY;
            eadk_timing_msleep(30);
            continue;
        }
        if (state == ST_OVER) {
            eadk_display_push_rect_uniform(eadk_screen_rect, eadk_color_black);
            draw_text(60, 80, "GAME OVER", true, rgb(255, 60, 60), eadk_color_black);
            draw_text(45, 120, "OK: recommencer", false, eadk_color_white, eadk_color_black);
            if (eadk_keyboard_key_down(k, eadk_key_ok)) { state = ST_TITLE; reset_level(0); }
            eadk_timing_msleep(30);
            continue;
        }
        if (state == ST_WIN) {
            eadk_display_push_rect_uniform(eadk_screen_rect, eadk_color_black);
            draw_text(70, 70, "GOAL !", true, rgb(255, 220, 0), eadk_color_black);
            draw_text(40, 110, "anneaux:", false, eadk_color_white, eadk_color_black);
            draw_int(140, 110, rings, false, eadk_color_white, eadk_color_black);
            draw_text(40, 130, "temps(s):", false, eadk_color_white, eadk_color_black);
            draw_int(140, 130, frame / 60, false, eadk_color_white, eadk_color_black);
            draw_text(50, 170, "Home/Back: quitter", false, eadk_color_white, eadk_color_black);
            if (eadk_keyboard_key_down(k, eadk_key_ok)) { state = ST_TITLE; reset_level(0); }
            eadk_timing_msleep(30);
            continue;
        }
        if (eadk_keyboard_key_down(k, eadk_key_left)) yaw -= 0.055f;
        if (eadk_keyboard_key_down(k, eadk_key_right)) yaw += 0.055f;
        rolling = eadk_keyboard_key_down(k, eadk_key_shift) && grounded;
        float maxs = rolling ? 4.6f : 3.1f;
        if (eadk_keyboard_key_down(k, eadk_key_up)) speed += 0.16f;
        if (eadk_keyboard_key_down(k, eadk_key_down)) speed -= 0.28f;
        if (speed < 0.0f) speed = 0.0f;
        if (speed > maxs) speed = maxs;
        if (rolling && speed < 2.2f) speed = 2.2f;
        if (eadk_keyboard_key_down(k, eadk_key_ok) && grounded) { vy = 9.5f; grounded = false; }
        px += sinf(yaw) * speed;
        pz += cosf(yaw) * speed;
        if (px < -34.0f) px = -34.0f;
        if (px > 34.0f) px = 34.0f;
        if (pz < 0.0f) pz = 0.0f;
        vy -= 0.55f;
        py += vy;
        float gh = ground_h(px, pz);
        if (py <= gh) { py = gh; vy = 0.0f; grounded = true; } else grounded = false;
        if (invuln > 0) invuln--;
        for (int i = 0; i < MAXRINGS; i++) {
            if (!ring_active[i]) continue;
            float ry = ground_h(ring_x[i], ring_z[i]) + 3.0f;
            float dx = px - ring_x[i], dz = pz - ring_z[i], dy = py - ry;
            if (dx * dx + dz * dz < 16.0f && dy * dy < 30.0f) { ring_active[i] = false; rings++; }
        }
        for (int i = 0; i < MAXSPRINGS; i++) {
            if (!spring_active[i]) continue;
            float sy = ground_h(0.0f, spring_z[i]);
            float dx = px - 0.0f, dz = pz - spring_z[i];
            if (dx * dx + dz * dz < 25.0f && py - sy < 6.0f) {
                spring_active[i] = false; vy = 17.0f; grounded = false;
                if (speed < 5.2f) speed = 5.2f;
            }
        }
        for (int i = 0; i < MAXFOES; i++) {
            if (!foe_active[i]) continue;
            float fx = 16.0f * sinf(frame * 0.02f + foe_phase[i]);
            float fy = ground_h(fx, foe_z[i]) + 2.2f;
            float dx = px - fx, dz = pz - foe_z[i], dy = py - fy;
            if (dx * dx + dz * dz < 20.0f && dy * dy < 25.0f) {
                if (rolling || !grounded) { foe_active[i] = false; rings += 5; }
                else if (invuln == 0) {
                    rings = 0;
                    invuln = 90; speed = 0.0f; vy = 6.0f; grounded = false;
                    state = ST_OVER;
                }
            }
        }
        if (pz >= goal_z) { if (act < ACTS - 1) reset_level(act + 1); else state = ST_WIN; }
        float camx = px - sinf(yaw) * 14.0f;
        float camz = pz - cosf(yaw) * 14.0f;
        float camy = py + 6.0f;
        nobjs = 0;
        for (int i = 0; i < MAXRINGS; i++) if (ring_active[i]) add_obj(0, ring_x[i], ground_h(ring_x[i], ring_z[i]) + 3.0f, ring_z[i], 3.0f, true, 0);
        for (int i = 0; i < MAXSPRINGS; i++) if (spring_active[i]) add_obj(1, 0.0f, ground_h(0.0f, spring_z[i]) + 1.5f, spring_z[i], 2.5f, true, 0);
        for (int i = 0; i < MAXFOES; i++) if (foe_active[i]) add_obj(2, 16.0f * sinf(frame * 0.02f + foe_phase[i]), ground_h(16.0f * sinf(frame * 0.02f + foe_phase[i]), foe_z[i]) + 2.2f, foe_z[i], 2.6f, true, foe_phase[i]);
        add_obj(3, 0.0f, ground_h(0.0f, goal_z) + 9.0f, goal_z, 0.0f, true, 0);
        for (int i = 0; i < nobjs; i++) {
            float fx = sinf(yaw), fz = cosf(yaw);
            objs[i].phase = (objs[i].x - camx) * fx + (objs[i].z - camz) * fz;
        }
        for (int i = 1; i < nobjs; i++) { obj_t t = objs[i]; int j = i - 1; while (j >= 0 && objs[j].phase < t.phase) { objs[j + 1] = objs[j]; j--; } objs[j + 1] = t; }
        for (band_y = 0; band_y < H; band_y += BAND) {
            for (int yy = 0; yy < BAND; yy++) {
                int y = band_y + yy;
                eadk_color_t c = (y < HORIZON) ? shade(rgb(90, 160, 255), 1.0f - (float)y / HORIZON * 0.35f) : rgb(40, 90, 40);
                for (int x = 0; x < W; x++) band[yy * W + x] = c;
            }
            draw_ground(camx, camz, yaw);
            for (int i = 0; i < nobjs; i++) {
                obj_t *o = &objs[i];
                if (o->type == 0) draw_circle_billboard(o->x, o->y, o->z, o->r, rgb(255, 210, 0), true, camx, camy, camz, yaw);
                else if (o->type == 1) draw_circle_billboard(o->x, o->y, o->z, o->r, rgb(255, 240, 60), false, camx, camy, camz, yaw);
                else if (o->type == 2) draw_circle_billboard(o->x, o->y, o->z, o->r, rgb(220, 40, 40), false, camx, camy, camz, yaw);
            }
            draw_goal(camx, camy, camz, yaw);
            draw_circle_billboard(px, py + 2.5f, pz, 2.4f, rolling ? rgb(255, 255, 255) : rgb(40, 80, 255), false, camx, camy, camz, yaw);
            eadk_display_push_rect((eadk_rect_t){0, band_y, W, BAND}, band);
        }
        draw_text(6, 6, "SRB2 3D", true, eadk_color_white, rgb(20, 40, 90));
        draw_text(6, 30, "anneaux:", false, eadk_color_white, rgb(20, 40, 90));
        draw_int(70, 30, rings, false, rgb(255, 255, 0), rgb(20, 40, 90));
        draw_text(150, 30, "vitesse:", false, eadk_color_white, rgb(20, 40, 90));
        draw_int(215, 30, (int)(speed * 10.0f), false, eadk_color_white, rgb(20, 40, 90));
        draw_text(6, 48, "fleches: tourner/avancer  OK: saut  Shift: roulade", false, eadk_color_white, rgb(20, 40, 90));
        if (invuln > 0) draw_text(250, 6, "!", true, rgb(255, 0, 0), rgb(20, 40, 90));
        draw_text(250, 30, "ACT", false, eadk_color_white, rgb(20, 40, 90));
        draw_int(285, 30, act + 1, false, rgb(255, 220, 0), rgb(20, 40, 90));
        if (msg_t > 0) {
            msg_t--;
            draw_text(act == 0 ? 100 : 110, 100, act == 0 ? "ACT 1" : (act == 1 ? "ACT 2" : "ACT 3"), true, rgb(255, 220, 0), rgb(10, 20, 60));
        }
        frame++;
        eadk_timing_msleep(16);
    }
}
