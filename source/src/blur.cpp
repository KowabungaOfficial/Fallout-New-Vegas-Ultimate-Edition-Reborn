// The blurs of the game's image effects, each kind with its own switch: radial blur (hits, explosions, gas, VATS), the soft blur with
// double vision ("Gaussian Blur": a crippled head, alcohol, chems, poison, flashes) and motion blur. The engine adds the strengths of
// every effect that is running up each frame. With a switch off that kind is taken out of the sum: flashes, tints and fades stay, and
// so does what blurs the world behind menus.
#include "common.h"
int g_blurSeen[4] = {}, g_blurCut[4] = {};                       // debug
static bool BehindMenus(uint32_t id) { return id == 0x32b38 || id == 0x44f34 || id == 0x4eee8; }      // PopupBackgroundFX, InterfaceBackgroundFX, PauseBackgroundFX
static void (__fastcall* o_Apply)(uint8_t*);
static void __fastcall Hk_Apply(uint8_t* inst) {
    uint8_t *form = *(uint8_t**)(inst + 0x1c), *sum = *(uint8_t**)0x11f91ac; ++g_blurSeen[0];
    if (!sum || (g_cfg.radialBlur && g_cfg.drinkBlur && g_cfg.motionBlur) || (form && BehindMenus(*(uint32_t*)(form + 0xc)))) { o_Apply(inst); return; }
    // blur 0x25c, double vision 0x264, radial blur 0x26c to 0x2a3, motion blur 0x2f0
    uint8_t soft[0x10], radial[0x38], motion[8]; memcpy(soft, sum + 0x25c, sizeof soft); memcpy(radial, sum + 0x26c, sizeof radial); memcpy(motion, sum + 0x2f0, sizeof motion);
    o_Apply(inst);
    if (!g_cfg.drinkBlur) { g_blurCut[2] += memcmp(sum + 0x25c, soft, sizeof soft) != 0; memcpy(sum + 0x25c, soft, sizeof soft); }
    if (!g_cfg.radialBlur) { g_blurCut[1] += memcmp(sum + 0x26c, radial, sizeof radial) != 0; memcpy(sum + 0x26c, radial, sizeof radial); }
    if (!g_cfg.motionBlur) { g_blurCut[3] += memcmp(sum + 0x2f0, motion, sizeof motion) != 0; memcpy(sum + 0x2f0, motion, sizeof motion); }
}
void BlurInstall() { GameCodeHook((void*)0x5297e0, (void*)&Hk_Apply, (void**)&o_Apply, "image effects"); }
