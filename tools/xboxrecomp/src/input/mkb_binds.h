#ifndef XBOXRECOMP_MKB_BINDS_H
#define XBOXRECOMP_MKB_BINDS_H

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rebindable native PC gameplay actions for Star Wars: Battlefront II */
typedef enum {
    MKB_ACT_FIRE = 0,
    MKB_ACT_ZOOM,
    MKB_ACT_SEC_FIRE,
    MKB_ACT_JUMP,
    MKB_ACT_SPRINT,
    MKB_ACT_CROUCH,
    MKB_ACT_RELOAD,
    MKB_ACT_LOCK_ON,
    MKB_ACT_INTERACT,
    MKB_ACT_SWITCH_PRIMARY,
    MKB_ACT_SWITCH_SECONDARY,
    MKB_ACT_SCOREBOARD,
    MKB_ACT_COUNT
} MkbAction;

/* Virtual bind codes above 0x100 represent mouse buttons; 0x01..0xFF are Windows VK codes. */
#define MKB_BIND_LMB  0x101
#define MKB_BIND_RMB  0x102
#define MKB_BIND_MMB  0x103
#define MKB_BIND_X1   0x104
#define MKB_BIND_X2   0x105

static inline void mkb_bindings_defaults(int out[MKB_ACT_COUNT])
{
    out[MKB_ACT_FIRE]             = MKB_BIND_LMB;  /* Right Trigger: Primary Fire */
    out[MKB_ACT_ZOOM]             = MKB_BIND_RMB;  /* Right Stick Click: Zoom / ADS */
    out[MKB_ACT_SEC_FIRE]         = 'Q';           /* Left Trigger: Secondary Fire / Grenade */
    out[MKB_ACT_JUMP]             = 0x20;          /* SPACE -> A: Jump */
    out[MKB_ACT_SPRINT]           = 0xA0;          /* LSHIFT -> Left Stick Click: Sprint */
    out[MKB_ACT_CROUCH]           = 0xA2;          /* LCTRL -> B: Crouch / Roll */
    out[MKB_ACT_RELOAD]           = 'R';           /* X: Reload */
    out[MKB_ACT_LOCK_ON]          = 'X';           /* X: Lock-On (vehicles / launchers) */
    out[MKB_ACT_INTERACT]         = 'E';           /* Y: Enter Vehicle / Interact */
    out[MKB_ACT_SWITCH_PRIMARY]   = '1';           /* White: Switch Primary Weapon */
    out[MKB_ACT_SWITCH_SECONDARY] = 'F';           /* Black: Switch Secondary Weapon */
    out[MKB_ACT_SCOREBOARD]       = 0x09;          /* TAB -> Back: Scoreboard / Map */
}

static inline const char *mkb_bind_action_label(MkbAction act)
{
    switch (act) {
    case MKB_ACT_FIRE:             return "Primary Fire";
    case MKB_ACT_ZOOM:             return "Zoom / ADS (R3)";
    case MKB_ACT_SEC_FIRE:         return "Secondary Fire / Grenade";
    case MKB_ACT_JUMP:             return "Jump";
    case MKB_ACT_SPRINT:           return "Sprint";
    case MKB_ACT_CROUCH:           return "Crouch / Roll";
    case MKB_ACT_RELOAD:           return "Reload (X)";
    case MKB_ACT_LOCK_ON:          return "Lock-On (X)";
    case MKB_ACT_INTERACT:         return "Enter Vehicle / Interact";
    case MKB_ACT_SWITCH_PRIMARY:   return "Switch Primary Weapon";
    case MKB_ACT_SWITCH_SECONDARY: return "Switch Secondary Weapon";
    case MKB_ACT_SCOREBOARD:       return "Scoreboard / Map";
    default:                       return "Unknown";
    }
}

static inline const char *mkb_bind_ini_key(MkbAction act)
{
    switch (act) {
    case MKB_ACT_FIRE:             return "bind_fire";
    case MKB_ACT_ZOOM:             return "bind_zoom";
    case MKB_ACT_SEC_FIRE:         return "bind_sec_fire";
    case MKB_ACT_JUMP:             return "bind_jump";
    case MKB_ACT_SPRINT:           return "bind_sprint";
    case MKB_ACT_CROUCH:           return "bind_crouch";
    case MKB_ACT_RELOAD:           return "bind_reload";
    case MKB_ACT_LOCK_ON:          return "bind_lock_on";
    case MKB_ACT_INTERACT:         return "bind_interact";
    case MKB_ACT_SWITCH_PRIMARY:   return "bind_switch_primary";
    case MKB_ACT_SWITCH_SECONDARY: return "bind_switch_secondary";
    case MKB_ACT_SCOREBOARD:       return "bind_scoreboard";
    default:                       return "";
    }
}

static inline const char *mkb_bind_code_name(int code)
{
    static const char s_letters[26][2] = {
        "A","B","C","D","E","F","G","H","I","J","K","L","M",
        "N","O","P","Q","R","S","T","U","V","W","X","Y","Z"
    };
    static const char s_digits[10][2] = {
        "0","1","2","3","4","5","6","7","8","9"
    };

    switch (code) {
    case MKB_BIND_LMB: return "LMB";
    case MKB_BIND_RMB: return "RMB";
    case MKB_BIND_MMB: return "MMB";
    case MKB_BIND_X1:  return "MOUSE4";
    case MKB_BIND_X2:  return "MOUSE5";
    case 0x20:         return "SPACE";
    case 0xA0:         return "LSHIFT";
    case 0xA1:         return "RSHIFT";
    case 0xA2:         return "LCTRL";
    case 0xA3:         return "RCTRL";
    case 0xA4:         return "LALT";
    case 0xA5:         return "RALT";
    case 0x09:         return "TAB";
    case 0x0D:         return "ENTER";
    case 0x08:         return "BACKSPACE";
    case 0x26:         return "UP";
    case 0x28:         return "DOWN";
    case 0x25:         return "LEFT";
    case 0x27:         return "RIGHT";
    default:
        break;
    }
    if (code >= 'A' && code <= 'Z')
        return s_letters[code - 'A'];
    if (code >= '0' && code <= '9')
        return s_digits[code - '0'];
    return "UNBOUND";
}

static inline int mkb_bind_streq_ci(const char *a, const char *b)
{
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static inline int mkb_bind_code_from_name(const char *name)
{
    if (!name || !*name)
        return 0;
    if (name[1] == '\0') {
        unsigned char ch = (unsigned char)toupper((unsigned char)name[0]);
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))
            return (int)ch;
        return 0;
    }
    if (mkb_bind_streq_ci(name, "LMB"))       return MKB_BIND_LMB;
    if (mkb_bind_streq_ci(name, "RMB"))       return MKB_BIND_RMB;
    if (mkb_bind_streq_ci(name, "MMB"))       return MKB_BIND_MMB;
    if (mkb_bind_streq_ci(name, "MOUSE4"))    return MKB_BIND_X1;
    if (mkb_bind_streq_ci(name, "MOUSE5"))    return MKB_BIND_X2;
    if (mkb_bind_streq_ci(name, "SPACE"))     return 0x20;
    if (mkb_bind_streq_ci(name, "LSHIFT"))    return 0xA0;
    if (mkb_bind_streq_ci(name, "RSHIFT"))    return 0xA1;
    if (mkb_bind_streq_ci(name, "LCTRL"))     return 0xA2;
    if (mkb_bind_streq_ci(name, "RCTRL"))     return 0xA3;
    if (mkb_bind_streq_ci(name, "LALT"))      return 0xA4;
    if (mkb_bind_streq_ci(name, "RALT"))      return 0xA5;
    if (mkb_bind_streq_ci(name, "TAB"))       return 0x09;
    if (mkb_bind_streq_ci(name, "ENTER"))     return 0x0D;
    if (mkb_bind_streq_ci(name, "BACKSPACE")) return 0x08;
    if (mkb_bind_streq_ci(name, "UP"))        return 0x26;
    if (mkb_bind_streq_ci(name, "DOWN"))      return 0x28;
    if (mkb_bind_streq_ci(name, "LEFT"))      return 0x25;
    if (mkb_bind_streq_ci(name, "RIGHT"))     return 0x27;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* XBOXRECOMP_MKB_BINDS_H */
