/* Mini démo SRB2 pour NumWorks : valide la chaîne EADK sans le moteur complet.
 * Le moteur SRB2 complet ne tient pas en RAM (voir README.numworks.md). */
#include <eadk.h>
#include <stdbool.h>
#include <stdint.h>

const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "SRB2";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

#define NW_YELLOW ((eadk_color_t)0xFFE0)
#define NW_SKY ((eadk_color_t)0x867F)

static void draw_frame(uint16_t x, uint16_t y, uint32_t t) {
    eadk_display_push_rect_uniform(eadk_screen_rect, NW_SKY);
    eadk_display_draw_string("SRB2 - NumWorks", (eadk_point_t){8, 12}, true, eadk_color_white, NW_SKY);
    eadk_display_draw_string("fleches: bouger  Home: quitter", (eadk_point_t){8, 40}, false, eadk_color_white, NW_SKY);
    eadk_display_draw_string("demake de validation", (eadk_point_t){8, 58}, false, eadk_color_white, NW_SKY);
    eadk_rect_t p = {x, y, 18, 18};
    eadk_display_push_rect_uniform(p, NW_YELLOW);
    eadk_display_draw_string("o", (eadk_point_t){x + 5, y + 1}, false, eadk_color_blue, NW_YELLOW);
    (void)t;
}

int main(void) {
    uint16_t x = (EADK_SCREEN_WIDTH - 18) / 2;
    uint16_t y = (EADK_SCREEN_HEIGHT - 18) / 2;
    uint32_t t = 0;
    draw_frame(x, y, t);
    while (true) {
        eadk_keyboard_state_t k = eadk_keyboard_scan();
        if (eadk_keyboard_key_down(k, eadk_key_home) || eadk_keyboard_key_down(k, eadk_key_back))
            return 0;
        if (eadk_keyboard_key_down(k, eadk_key_left) && x > 0) x -= 4;
        if (eadk_keyboard_key_down(k, eadk_key_right) && x < EADK_SCREEN_WIDTH - 18) x += 4;
        if (eadk_keyboard_key_down(k, eadk_key_up) && y > 70) y -= 4;
        if (eadk_keyboard_key_down(k, eadk_key_down) && y < EADK_SCREEN_HEIGHT - 18) y += 4;
        draw_frame(x, y, ++t);
        eadk_timing_msleep(16);
    }
}
