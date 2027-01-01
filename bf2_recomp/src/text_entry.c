/*
 * text_entry.c - type into BF2's on-screen keyboard with the host keyboard.
 *
 * Every text field in the Xbox shell (profile names, session names, the
 * Direct IP address) is one Lua screen, ifs_vkeyboard, and it still has the
 * PC build's Input_KeyDown(this, ascii) handler: 10 accepts, 8 deletes and
 * 32..126 are typed (ModTools Shell/scripts/ifs_vkeyboard.lua; the Xbox
 * shell.lvl has the same function). The Xbox engine still dispatches that
 * event: GUI input 0x20, "KeyDown", in the name table at 0x004AAA28, handed
 * to Lua as a number by sub_0024F020. Nothing on the Xbox posts one, though,
 * so the handler never runs. This posts them.
 *
 * Once a frame, at the top of the GUI update (sub_0024E150, hand-patched in
 * recomp_0031.c), this looks for a viewport showing ifs_vkeyboard with no
 * popup or error box over it. It switches the runtime's text entry to match
 * (keyboard.h): while it is on, the keys type rather than drive the pad.
 * Then it posts what was typed to that viewport through the engine's own
 * call, sub_0024F280(viewport, input, value), the one the pad's inputs go
 * through. The GUI update dispatches the events later in the same call.
 *
 * GUI viewports: MEM32(0x004AA9F0) points at four of 0x24C bytes. Each
 * keeps the Lua name of its screen at +0x34 (copied by sub_0024E410), of its
 * open popup at +0x74 (ScriptCB_IsPopupOpen, 0x000387B0) and of its error
 * box at +0xB4 (ScriptCB_IsErrorBoxOpen, 0x00038E60).
 *
 * The Xbox game has no in-game text chat (ingame.lvl has no text field), so
 * the shell's keyboard screen is the only place that takes text.
 *
 * RECOMP_TEXT_INPUT=0 turns this off, which leaves the keyboard as the pad.
 * RECOMP_TEXT_TRACE prints each character posted. RECOMP_TEXT_INJECT=<text>
 * types <text> ("\n" is Enter, "\b" Backspace) into each keyboard screen, a
 * second after it comes up, for driving the shell with no one at it.
 */
#include "keyboard.h"
#include "recomp_types.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void sub_0024F280(void);

#define GUI_VIEWPORTS_VA   0x004AA9F0u   /* pointer to 4 viewports */
#define GUI_VIEWPORT_SIZE  0x24Cu
#define GUI_SCREEN_NAME    0x34u
#define GUI_POPUP_NAME     0x74u
#define GUI_ERRORBOX_NAME  0xB4u
#define GUI_INPUT_MISC     0x02u         /* X: backspace, or clear at first */
#define GUI_INPUT_KEYDOWN  0x20u
#define TEXT_PER_FRAME     4             /* the event pool is small */

static const char k_vkeyboard[] = "ifs_vkeyboard";

static int name_is(uint32_t va, const char *s)
{
    size_t i;
    for (i = 0; s[i]; i++)
        if (MEM8(va + i) != (uint8_t)s[i])
            return 0;
    return MEM8(va + i) == 0;
}

/* The viewport the keyboard types into, or 0: the first one showing the
 * keyboard screen with nothing over it. */
static uint32_t text_viewport(void)
{
    uint32_t base = MEM32(GUI_VIEWPORTS_VA);
    int i;

    if (!base)
        return 0;
    for (i = 0; i < 4; i++) {
        uint32_t vp = base + (uint32_t)i * GUI_VIEWPORT_SIZE;
        if (name_is(vp + GUI_SCREEN_NAME, k_vkeyboard)
            && MEM8(vp + GUI_POPUP_NAME) == 0
            && MEM8(vp + GUI_ERRORBOX_NAME) == 0)
            return vp;
    }
    return 0;
}

static void post_input(uint32_t vp, uint32_t input, int value)
{
    uint32_t ebp_save = g_ebp, seh_save = g_seh_ebp;

    /* sub_0024F280(viewport, input, value): stdcall, pops its three. */
    PUSH32(g_esp, (uint32_t)value);
    PUSH32(g_esp, input);
    PUSH32(g_esp, vp);
    PUSH32(g_esp, 0x0024E150u);          /* as if from the GUI update */
    RECOMP_ABI_CALL(0x0024F280u, sub_0024F280);
    g_ebp = ebp_save;
    g_seh_ebp = seh_save;
    if (getenv("RECOMP_TEXT_TRACE")) {
        fprintf(stderr, "[TEXT] input 0x%02X value %d to viewport 0x%08X\n",
                input, value, vp);
        fflush(stderr);
    }
}

/* RECOMP_TEXT_INJECT: queue the text once the screen has been up ~1 s. */
static void inject(uint32_t vp)
{
    static const char *text;
    static int checked, frames;
    static uint32_t last_vp;
    const char *p;

    if (!checked) {
        checked = 1;
        text = getenv("RECOMP_TEXT_INJECT");
    }
    if (!text || !*text)
        return;
    if (vp != last_vp) {
        last_vp = vp;
        frames = 0;
    }
    if (!vp || ++frames != 60)
        return;
    for (p = text; *p; p++) {
        if (p[0] == '\\' && (p[1] == 'n' || p[1] == 'b')) {
            xbox_InputTextPush(p[1] == 'n' ? 10 : 8);
            p++;
        } else {
            xbox_InputTextPush((unsigned char)*p);
        }
    }
}

/* Called from the top of sub_0024E150, on the thread that runs the GUI. */
void bf2_text_entry_frame(void)
{
    static int enabled = -1;
    static int logged, typed;
    uint32_t vp;
    int n, ch;

    if (enabled < 0) {
        const char *e = getenv("RECOMP_TEXT_INPUT");
        enabled = !(e && *e == '0');
    }
    if (!enabled)
        return;

    vp = text_viewport();
    xbox_InputTextSetActive(vp != 0);
    inject(vp);
    if (!vp) {
        typed = 0;
        return;
    }
    if (!logged) {
        logged = 1;
        fprintf(stderr, "[TEXT] keyboard screen up: typing goes to it\n");
        fflush(stderr);
    }
    /* Enter accepts and changes the screen: what follows it this frame
     * would go to the next one, so it waits and is dropped.
     *
     * The field opens holding its current value ("Player 1"), which the
     * pad's first press clears; Input_KeyDown only appends. So the first
     * character typed is preceded by the pad's Backspace (Misc), which on
     * a screen's first action clears the entry. */
    for (n = 0; n < TEXT_PER_FRAME && (ch = xbox_InputTextPop()) >= 0; n++) {
        if (!typed && ch >= 32)
            post_input(vp, GUI_INPUT_MISC, 0);
        typed = 1;
        post_input(vp, GUI_INPUT_KEYDOWN, ch);
        if (ch == 10)
            break;
    }
}
