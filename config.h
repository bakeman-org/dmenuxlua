// filename: config.h
// =============================================================================
//  配置系统（header-only）
//  - 所有配置解析、默认值、热重载逻辑都在此文件中
//  - 只有一个翻译单元（main.c）包含此头文件，因此使用 static 即可
//  - 无 config.c，程序只需 main.c + config.h 两个源文件
// =============================================================================
#ifndef DMENU_CONFIG_H
#define DMENU_CONFIG_H

#include <time.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <errno.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#define MAX_FONTS 16

/* --------------------------------------------------------------------------
 *  枚举类型
 * -------------------------------------------------------------------------- */
typedef enum {
    MATCH_NORMAL = 0,
    MATCH_PREFIX,
    MATCH_FUZZY,
} MatchAlgorithm;

typedef enum {
    ANCHOR_TOP_LEFT, ANCHOR_TOP, ANCHOR_TOP_RIGHT,
    ANCHOR_RIGHT, ANCHOR_CENTER,
    ANCHOR_BOTTOM_RIGHT, ANCHOR_BOTTOM, ANCHOR_BOTTOM_LEFT,
    ANCHOR_LEFT,
} AnchorPos;

typedef enum {
    CURSOR_BAR = 0,
    CURSOR_BLOCK,
    CURSOR_UNDERSCORE,
} CursorStyle;

typedef enum {
    PET_LEFT = 0,
    PET_RIGHT,
    PET_TOP,
    PET_BOTTOM,
} PetSide;

/* --------------------------------------------------------------------------
 *  动画缓动曲线（Material Design 3）
 * -------------------------------------------------------------------------- */
typedef enum {
    EASE_STANDARD = 0,          /* cubic-bezier(0.2, 0.0, 0.0, 1.0) */
    EASE_EMPHASIZED_DECELERATE, /* cubic-bezier(0.05, 0.7, 0.1, 1.0) */
    EASE_EMPHASIZED_ACCELERATE, /* cubic-bezier(0.3, 0.0, 0.8, 0.15) */
    EASE_DECELERATE,            /* cubic-bezier(0.0, 0.0, 0.2, 1.0) */
    EASE_ACCELERATE,            /* cubic-bezier(0.4, 0.0, 1.0, 1.0) */
    EASE_LINEAR,                /* linear */
} EasingCurve;

/* --------------------------------------------------------------------------
 *  动画进入 / 退出方向
 * -------------------------------------------------------------------------- */
typedef enum {
    DIR_AUTO = 0,        /* 由 anchor 自动推导（默认） */
    DIR_CENTER,          /* 无位移：纯淡入淡出 + 缩放 */
    DIR_TOP,             /* 从屏幕上方滑入 / 向上滑出 */
    DIR_BOTTOM,          /* 从屏幕下方滑入 / 向下滑出 */
    DIR_LEFT,            /* 从屏幕左侧滑入 / 向左滑出 */
    DIR_RIGHT,           /* 从屏幕右侧滑入 / 向右滑出 */
    DIR_TOP_LEFT,        /* 对角线：左上 */
    DIR_TOP_RIGHT,       /* 对角线：右上 */
    DIR_BOTTOM_LEFT,     /* 对角线：左下 */
    DIR_BOTTOM_RIGHT,    /* 对角线：右下 */
} Direction;

/* --------------------------------------------------------------------------
 *  Config 结构体
 * -------------------------------------------------------------------------- */
typedef struct {
    /* 行为 */
    bool multi_instance;
    bool print_index;
    MatchAlgorithm matching_algorithm;

    /* 字体 */
    char *font_family;
    int   font_size;
    char *font_fallbacks[MAX_FONTS];
    int   n_fallbacks;

    /* 窗口几何 */
    int width, height;          /* 像素；0 = 自动 */
    int width_pct, height_pct;  /* 百分比；-1 = 未设置 */
    int min_width;
    AnchorPos anchor;
    int margin_top, margin_bottom, margin_left, margin_right;

    /* 布局 */
    int pad_top, pad_bottom, pad_left, pad_right;
    int border_width;
    int outline_width;
    int corner_radius;
    int result_spacing;
    int num_results;

    /* 颜色 */
    char *col_bg, *col_fg;
    char *col_input, *col_input_bg;
    char *col_prompt, *col_prompt_bg;
    char *col_placeholder;
    char *col_selection, *col_selection_bg;
    char *col_result_alt, *col_result_alt_bg;
    char *col_border, *col_outline;
    char *col_out;

    /* 提示 */
    char *prompt_text;
    char *placeholder_text;

    /* 光标 */
    CursorStyle cursor_style;
    int cursor_thickness;
    char *cursor_color;

    /* 动画（Material Design 3 风格 + 方向性滑入 / 滑出） */
    bool    animation;
    int     enter_ms;
    int     exit_ms;
    Direction enter_from;       /* 进入起始方向 */
    Direction exit_to;          /* 退出终止方向 */
    int     enter_distance;     /* 进入位移距离（像素） */
    int     exit_distance;      /* 退出位移距离（像素） */
    double  enter_scale;        /* 进入起始缩放（1.0 = 无缩放） */
    double  exit_scale;         /* 退出终止缩放 */
    double  opacity_min;        /* 动画过程最小不透明度 */
    int     hold_ms;            /* 退出前保持终帧时长 */
    EasingCurve enter_easing;
    EasingCurve exit_easing;

    /* 内置宠物：加载预绘制的 XPM 帧，窗口贴在 dmenu 旁边 */
    bool    pet_enabled;
    char   *pet_asset;     /* XPM 文件或帧目录（0.xpm, 1.xpm, ...） */
    char   *pet_body;      /* XPM 键 w 的颜色 */
    char   *pet_outline;   /* XPM 键 # 的颜色 */
    char   *pet_accent;    /* XPM 键 p 的颜色 */
    int     pet_scale;     /* 整数倍最近邻缩放 */
    int     pet_bob;       /* 上下漂浮幅度（像素，0 = 关闭） */
    PetSide pet_side;
    int     pet_gap;
    int     pet_frame_ms;

    /* 源文件 */
    char  *path;
    time_t mtime;
} Config;

static Config cfg;

/* ==========================================================================
 *  内部工具
 * ========================================================================== */
static char *
xstrdup_(const char *s)
{
    if (!s) return NULL;
    char *r = strdup(s);
    if (!r) { perror("strdup"); exit(1); }
    return r;
}

static void
replace_str_(char **dst, const char *src)
{
    if (*dst) { free(*dst); *dst = NULL; }
    if (src) *dst = xstrdup_(src);
}

/* ==========================================================================
 *  默认值
 * ========================================================================== */
static void
config_defaults(Config *c)
{
    memset(c, 0, sizeof(*c));

    c->multi_instance     = false;
    c->print_index        = false;
    c->matching_algorithm = MATCH_NORMAL;

    c->font_family = xstrdup_("sans-serif");
    c->font_size   = 16;
    c->n_fallbacks = 0;

    c->width = 0; c->height = 0;
    c->width_pct = -1; c->height_pct = -1;
    c->min_width  = 400;
    c->anchor     = ANCHOR_BOTTOM;
    c->margin_top = c->margin_bottom = c->margin_left = c->margin_right = 0;

    c->pad_top = c->pad_bottom = c->pad_left = c->pad_right = 8;
    c->border_width   = 0;
    c->outline_width  = 0;
    c->corner_radius  = 0;
    c->result_spacing = 0;
    c->num_results    = 5;

    /* Dracula 风格默认配色 */
    c->col_bg            = xstrdup_("#282a36");
    c->col_fg            = xstrdup_("#f8f8f2");
    c->col_input         = NULL;
    c->col_input_bg      = xstrdup_("#00000000");
    c->col_prompt        = NULL;
    c->col_prompt_bg     = xstrdup_("#00000000");
    c->col_placeholder   = xstrdup_("#6272a4");
    c->col_selection     = NULL;
    c->col_selection_bg  = xstrdup_("#bd93f9");
    c->col_result_alt    = NULL;
    c->col_result_alt_bg = xstrdup_("#00000000");
    c->col_border        = xstrdup_("#bd93f9");
    c->col_outline       = xstrdup_("#080800");
    c->col_out           = xstrdup_("#50fa7b");

    c->prompt_text      = xstrdup_("❯ ");
    c->placeholder_text = NULL;

    c->cursor_style     = CURSOR_BAR;
    c->cursor_thickness = 2;
    c->cursor_color     = NULL;

    /* 动画默认值：Material 3 风格 */
    c->animation        = false;
    c->enter_ms         = 120;
    c->exit_ms          = 100;
    c->enter_from       = DIR_AUTO;
    c->exit_to          = DIR_AUTO;
    c->enter_distance   = 16;
    c->exit_distance    = 24;
    c->enter_scale      = 0.98;
    c->exit_scale       = 0.98;
    c->opacity_min      = 0.35;
    c->hold_ms          = 0;
    c->enter_easing     = EASE_EMPHASIZED_DECELERATE;
    c->exit_easing      = EASE_EMPHASIZED_ACCELERATE;

    c->pet_enabled  = false;
    c->pet_asset    = xstrdup_("assets/ghost-pet");
    c->pet_body     = xstrdup_("#f8f8f2");
    c->pet_outline  = xstrdup_("#282a36");
    c->pet_accent   = xstrdup_("#bd93f9");
    c->pet_scale    = 1;
    c->pet_bob      = 4;
    c->pet_side     = PET_RIGHT;
    c->pet_gap      = 0;
    c->pet_frame_ms = 300;

    c->path  = NULL;
    c->mtime = 0;
}

static void
config_free(Config *c)
{
    free(c->font_family);
    for (int i = 0; i < c->n_fallbacks; i++) free(c->font_fallbacks[i]);
    free(c->col_bg); free(c->col_fg);
    free(c->col_input); free(c->col_input_bg);
    free(c->col_prompt); free(c->col_prompt_bg);
    free(c->col_placeholder);
    free(c->col_selection); free(c->col_selection_bg);
    free(c->col_result_alt); free(c->col_result_alt_bg);
    free(c->col_border); free(c->col_outline);
    free(c->col_out);
    free(c->prompt_text);
    free(c->placeholder_text);
    free(c->cursor_color);
    free(c->pet_asset);
    free(c->pet_body);
    free(c->pet_outline);
    free(c->pet_accent);
    free(c->path);
    memset(c, 0, sizeof(*c));
}

/* ==========================================================================
 *  枚举解析
 * ========================================================================== */
static AnchorPos
config_anchor_parse(const char *s)
{
    if (!s) return ANCHOR_BOTTOM;
    if (!strcasecmp(s, "top-left"))     return ANCHOR_TOP_LEFT;
    if (!strcasecmp(s, "top"))          return ANCHOR_TOP;
    if (!strcasecmp(s, "top-right"))    return ANCHOR_TOP_RIGHT;
    if (!strcasecmp(s, "right"))        return ANCHOR_RIGHT;
    if (!strcasecmp(s, "bottom-right")) return ANCHOR_BOTTOM_RIGHT;
    if (!strcasecmp(s, "bottom"))       return ANCHOR_BOTTOM;
    if (!strcasecmp(s, "bottom-left"))  return ANCHOR_BOTTOM_LEFT;
    if (!strcasecmp(s, "left"))         return ANCHOR_LEFT;
    if (!strcasecmp(s, "center"))       return ANCHOR_CENTER;
    return ANCHOR_BOTTOM;
}

static EasingCurve
config_easing_parse(const char *s)
{
    if (!s) return EASE_EMPHASIZED_DECELERATE;
    if (!strcasecmp(s, "standard"))               return EASE_STANDARD;
    if (!strcasecmp(s, "emphasized-decelerate"))  return EASE_EMPHASIZED_DECELERATE;
    if (!strcasecmp(s, "emphasized-accelerate"))  return EASE_EMPHASIZED_ACCELERATE;
    if (!strcasecmp(s, "decelerate"))             return EASE_DECELERATE;
    if (!strcasecmp(s, "accelerate"))             return EASE_ACCELERATE;
    if (!strcasecmp(s, "linear"))                 return EASE_LINEAR;
    return EASE_EMPHASIZED_DECELERATE;
}

static Direction
config_direction_parse(const char *s)
{
    if (!s) return DIR_AUTO;
    if (!strcasecmp(s, "auto"))          return DIR_AUTO;
    if (!strcasecmp(s, "center"))        return DIR_CENTER;
    if (!strcasecmp(s, "top"))           return DIR_TOP;
    if (!strcasecmp(s, "bottom"))        return DIR_BOTTOM;
    if (!strcasecmp(s, "left"))          return DIR_LEFT;
    if (!strcasecmp(s, "right"))         return DIR_RIGHT;
    if (!strcasecmp(s, "top-left"))      return DIR_TOP_LEFT;
    if (!strcasecmp(s, "top-right"))     return DIR_TOP_RIGHT;
    if (!strcasecmp(s, "bottom-left"))   return DIR_BOTTOM_LEFT;
    if (!strcasecmp(s, "bottom-right"))  return DIR_BOTTOM_RIGHT;
    return DIR_AUTO;
}

/* ==========================================================================
 *  主题预设
 * ========================================================================== */
static void
apply_theme(Config *c, const char *name)
{
    if (!name) return;
#define SET(f, v) replace_str_(&c->f, v)

    if (!strcasecmp(name, "dracula")) {
        SET(col_bg,"#282a36"); SET(col_fg,"#f8f8f2");
        SET(col_input,"#f8f8f2"); SET(col_input_bg,"#00000000");
        SET(col_prompt,"#bd93f9"); SET(col_prompt_bg,"#00000000");
        SET(col_placeholder,"#6272a4");
        SET(col_selection,"#ffffff"); SET(col_selection_bg,"#bd93f9");
        SET(col_result_alt,"#c0caf5"); SET(col_result_alt_bg,"#00000000");
        SET(col_border,"#bd93f9"); SET(col_outline,"#080800");
        SET(col_out,"#50fa7b");
    } else if (!strcasecmp(name, "gruvbox")) {
        SET(col_bg,"#282828"); SET(col_fg,"#ebdbb2");
        SET(col_input,"#ebdbb2"); SET(col_input_bg,"#00000000");
        SET(col_prompt,"#fabd2f"); SET(col_prompt_bg,"#00000000");
        SET(col_placeholder,"#928374");
        SET(col_selection,"#ebdbb2"); SET(col_selection_bg,"#98971a");
        SET(col_result_alt,"#d5c4a1"); SET(col_result_alt_bg,"#00000000");
        SET(col_border,"#98971a"); SET(col_outline,"#3c3836");
        SET(col_out,"#8ec07c");
    } else if (!strcasecmp(name, "nord")) {
        SET(col_bg,"#2e3440"); SET(col_fg,"#d8dee9");
        SET(col_input,"#d8dee9"); SET(col_input_bg,"#00000000");
        SET(col_prompt,"#81a1c1"); SET(col_prompt_bg,"#00000000");
        SET(col_placeholder,"#4c566a");
        SET(col_selection,"#2e3440"); SET(col_selection_bg,"#88c0d0");
        SET(col_result_alt,"#e5e9f0"); SET(col_result_alt_bg,"#00000000");
        SET(col_border,"#88c0d0"); SET(col_outline,"#3b4252");
        SET(col_out,"#a3be8c");
    } else if (!strcasecmp(name, "solarized")) {
        SET(col_bg,"#002b36"); SET(col_fg,"#839496");
        SET(col_input,"#839496"); SET(col_input_bg,"#00000000");
        SET(col_prompt,"#b58900"); SET(col_prompt_bg,"#00000000");
        SET(col_placeholder,"#586e75");
        SET(col_selection,"#002b36"); SET(col_selection_bg,"#839496");
        SET(col_result_alt,"#93a1a1"); SET(col_result_alt_bg,"#00000000");
        SET(col_border,"#268bd2"); SET(col_outline,"#073642");
        SET(col_out,"#859900");
    } else if (!strcasecmp(name, "tokyonight")) {
        SET(col_bg,"#1a1b26"); SET(col_fg,"#c0caf5");
        SET(col_input,"#c0caf5"); SET(col_input_bg,"#00000000");
        SET(col_prompt,"#bb9af7"); SET(col_prompt_bg,"#00000000");
        SET(col_placeholder,"#565f89");
        SET(col_selection,"#1a1b26"); SET(col_selection_bg,"#7aa2f7");
        SET(col_result_alt,"#9aa5ce"); SET(col_result_alt_bg,"#00000000");
        SET(col_border,"#7aa2f7"); SET(col_outline,"#1f2335");
        SET(col_out,"#9ece6a");
    }
#undef SET
}

/* ==========================================================================
 *  Lua 字段读取辅助
 * ========================================================================== */
static int
get_bool_(lua_State *L, int idx, const char *k, int def)
{
    lua_getfield(L, idx, k);
    int v = lua_isboolean(L, -1) ? lua_toboolean(L, -1) : def;
    lua_pop(L, 1);
    return v;
}
static int
get_int_(lua_State *L, int idx, const char *k, int def)
{
    lua_getfield(L, idx, k);
    int v = lua_isnumber(L, -1) ? (int)lua_tointeger(L, -1) : def;
    lua_pop(L, 1);
    return v;
}
static double
get_num_(lua_State *L, int idx, const char *k, double def)
{
    lua_getfield(L, idx, k);
    double v = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : def;
    lua_pop(L, 1);
    return v;
}
static char *
get_str_alloc_(lua_State *L, int idx, const char *k)
{
    lua_getfield(L, idx, k);
    char *v = lua_isstring(L, -1) ? strdup(lua_tostring(L, -1)) : NULL;
    lua_pop(L, 1);
    return v;
}
static void
get_color_(lua_State *L, int idx, const char *k, char **dst)
{
    lua_getfield(L, idx, k);
    if (lua_isstring(L, -1)) replace_str_(dst, lua_tostring(L, -1));
    lua_pop(L, 1);
}

/* 解析 "800" 或 "60%" */
static void
get_dimension_(lua_State *L, int idx, const char *k, int *px, int *pct)
{
    lua_getfield(L, idx, k);
    if (lua_isnumber(L, -1)) {
        *px = (int)lua_tointeger(L, -1); *pct = -1;
    } else if (lua_isstring(L, -1)) {
        const char *s = lua_tostring(L, -1);
        char *end; long v = strtol(s, &end, 10);
        if (*end == '%') { *pct = (int)v; *px = 0; }
        else             { *px = (int)v;  *pct = -1; }
    }
    lua_pop(L, 1);
}

/* 解析 {top=,bottom=,left=,right=} 或单数字 */
static void
get_box_(lua_State *L, int idx, const char *k,
         int *top, int *bottom, int *left, int *right)
{
    lua_getfield(L, idx, k);
    if (lua_isnumber(L, -1)) {
        int v = (int)lua_tointeger(L, -1);
        *top = *bottom = *left = *right = v;
    } else if (lua_istable(L, -1)) {
        *top    = get_int_(L, -1, "top",    *top);
        *bottom = get_int_(L, -1, "bottom", *bottom);
        *left   = get_int_(L, -1, "left",   *left);
        *right  = get_int_(L, -1, "right",  *right);
    }
    lua_pop(L, 1);
}

/* ==========================================================================
 *  各 section 解析
 * ========================================================================== */
static void
parse_behavior(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "behavior");
    if (lua_istable(L, -1)) {
        c->multi_instance = get_bool_(L, -1, "multi_instance", c->multi_instance);
        c->print_index    = get_bool_(L, -1, "print_index",    c->print_index);
        char *alg = get_str_alloc_(L, -1, "matching_algorithm");
        if (alg) {
            if      (!strcasecmp(alg, "prefix")) c->matching_algorithm = MATCH_PREFIX;
            else if (!strcasecmp(alg, "fuzzy"))  c->matching_algorithm = MATCH_FUZZY;
            else                                 c->matching_algorithm = MATCH_NORMAL;
            free(alg);
        }
    }
    lua_pop(L, 1);
}

static void
parse_font(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "font");
    if (lua_istable(L, -1)) {
        char *fam = get_str_alloc_(L, -1, "family");
        if (fam) { replace_str_(&c->font_family, fam); free(fam); }
        c->font_size = get_int_(L, -1, "size", c->font_size);

        lua_getfield(L, -1, "fallbacks");
        if (lua_istable(L, -1)) {
            for (int i = 0; i < c->n_fallbacks; i++) free(c->font_fallbacks[i]);
            c->n_fallbacks = 0;
            int n = (int)lua_rawlen(L, -1);
            for (int i = 1; i <= n && c->n_fallbacks < MAX_FONTS; i++) {
                lua_rawgeti(L, -1, i);
                if (lua_isstring(L, -1))
                    c->font_fallbacks[c->n_fallbacks++] = strdup(lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

static void
parse_window(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "window");
    if (lua_istable(L, -1)) {
        get_dimension_(L, -1, "width",  &c->width,  &c->width_pct);
        get_dimension_(L, -1, "height", &c->height, &c->height_pct);
        c->min_width = get_int_(L, -1, "min_width", c->min_width);
        char *anc = get_str_alloc_(L, -1, "anchor");
        if (anc) { c->anchor = config_anchor_parse(anc); free(anc); }
        get_box_(L, -1, "margin",
                 &c->margin_top, &c->margin_bottom,
                 &c->margin_left, &c->margin_right);
    }
    lua_pop(L, 1);
}

static void
parse_layout(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "layout");
    if (lua_istable(L, -1)) {
        get_box_(L, -1, "padding",
                 &c->pad_top, &c->pad_bottom, &c->pad_left, &c->pad_right);
        c->border_width   = get_int_(L, -1, "border_width",   c->border_width);
        c->outline_width  = get_int_(L, -1, "outline_width",  c->outline_width);
        c->corner_radius  = get_int_(L, -1, "corner_radius",  c->corner_radius);
        c->result_spacing = get_int_(L, -1, "result_spacing", c->result_spacing);
        c->num_results    = get_int_(L, -1, "num_results",    c->num_results);
    }
    lua_pop(L, 1);
}

static void
parse_colors(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "colors");
    if (lua_istable(L, -1)) {
        get_color_(L, -1, "background",                    &c->col_bg);
        get_color_(L, -1, "foreground",                    &c->col_fg);
        get_color_(L, -1, "input",                         &c->col_input);
        get_color_(L, -1, "input_background",              &c->col_input_bg);
        get_color_(L, -1, "prompt",                        &c->col_prompt);
        get_color_(L, -1, "prompt_background",             &c->col_prompt_bg);
        get_color_(L, -1, "placeholder",                   &c->col_placeholder);
        get_color_(L, -1, "selection",                     &c->col_selection);
        get_color_(L, -1, "selection_background",          &c->col_selection_bg);
        get_color_(L, -1, "alternate_result",              &c->col_result_alt);
        get_color_(L, -1, "alternate_result_background",   &c->col_result_alt_bg);
        get_color_(L, -1, "border",                        &c->col_border);
        get_color_(L, -1, "outline",                       &c->col_outline);
        get_color_(L, -1, "out",                           &c->col_out);
    }
    lua_pop(L, 1);
}

static void
parse_prompt(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "prompt");
    if (lua_istable(L, -1)) {
        char *t = get_str_alloc_(L, -1, "text");
        if (t) { replace_str_(&c->prompt_text, t); free(t); }
        char *p = get_str_alloc_(L, -1, "placeholder");
        if (p) { replace_str_(&c->placeholder_text, p); free(p); }
    }
    lua_pop(L, 1);
}

static void
parse_cursor(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "cursor");
    if (lua_istable(L, -1)) {
        char *st = get_str_alloc_(L, -1, "style");
        if (st) {
            if      (!strcasecmp(st, "block"))      c->cursor_style = CURSOR_BLOCK;
            else if (!strcasecmp(st, "underscore")) c->cursor_style = CURSOR_UNDERSCORE;
            else                                     c->cursor_style = CURSOR_BAR;
            free(st);
        }
        c->cursor_thickness = get_int_(L, -1, "thickness", c->cursor_thickness);
        get_color_(L, -1, "color", &c->cursor_color);
    }
    lua_pop(L, 1);
}

static void
parse_pet(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "pet");
    if (lua_istable(L, -1)) {
        c->pet_enabled = get_bool_(L, -1, "enabled", c->pet_enabled);
        char *asset = get_str_alloc_(L, -1, "asset");
        if (asset) { replace_str_(&c->pet_asset, asset); free(asset); }
        char *body = get_str_alloc_(L, -1, "body");
        if (body) { replace_str_(&c->pet_body, body); free(body); }
        char *outline = get_str_alloc_(L, -1, "outline");
        if (outline) { replace_str_(&c->pet_outline, outline); free(outline); }
        char *accent = get_str_alloc_(L, -1, "accent");
        if (accent) { replace_str_(&c->pet_accent, accent); free(accent); }
        c->pet_scale = get_int_(L, -1, "scale", c->pet_scale);
        if (c->pet_scale < 1) c->pet_scale = 1;
        c->pet_bob = get_int_(L, -1, "bob", c->pet_bob);
        char *side = get_str_alloc_(L, -1, "side");
        if (side) {
            if      (!strcasecmp(side, "left"))   c->pet_side = PET_LEFT;
            else if (!strcasecmp(side, "top"))    c->pet_side = PET_TOP;
            else if (!strcasecmp(side, "bottom")) c->pet_side = PET_BOTTOM;
            else                                  c->pet_side = PET_RIGHT;
            free(side);
        }
        c->pet_gap      = get_int_(L, -1, "gap", c->pet_gap);
        c->pet_frame_ms = get_int_(L, -1, "frame_ms", c->pet_frame_ms);
    }
    lua_pop(L, 1);
}

static void
parse_animation(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "animation");
    if (lua_istable(L, -1)) {
        c->animation        = get_bool_(L, -1, "enabled",        c->animation);
        c->enter_ms         = get_int_ (L, -1, "enter_ms",       c->enter_ms);
        c->exit_ms          = get_int_ (L, -1, "exit_ms",        c->exit_ms);
        c->enter_distance   = get_int_ (L, -1, "enter_distance", c->enter_distance);
        c->exit_distance    = get_int_ (L, -1, "exit_distance",  c->exit_distance);
        c->enter_scale      = get_num_ (L, -1, "enter_scale",    c->enter_scale);
        c->exit_scale       = get_num_ (L, -1, "exit_scale",     c->exit_scale);
        c->opacity_min      = get_num_ (L, -1, "opacity_min",    c->opacity_min);
        c->hold_ms          = get_int_ (L, -1, "hold_ms",        c->hold_ms);
        char *ef = get_str_alloc_(L, -1, "enter_from");
        if (ef) { c->enter_from = config_direction_parse(ef); free(ef); }
        char *et = get_str_alloc_(L, -1, "exit_to");
        if (et) { c->exit_to = config_direction_parse(et); free(et); }
        char *ee = get_str_alloc_(L, -1, "enter_easing");
        if (ee) { c->enter_easing = config_easing_parse(ee); free(ee); }
        char *xe = get_str_alloc_(L, -1, "exit_easing");
        if (xe) { c->exit_easing  = config_easing_parse(xe); free(xe); }
    }
    lua_pop(L, 1);
}

static void
parse_config(lua_State *L, Config *c)
{
    lua_getfield(L, -1, "theme");
    if (lua_isstring(L, -1)) apply_theme(c, lua_tostring(L, -1));
    lua_pop(L, 1);

    parse_behavior (L, c);
    parse_font     (L, c);
    parse_window   (L, c);
    parse_layout   (L, c);
    parse_colors   (L, c);
    parse_prompt   (L, c);
    parse_cursor   (L, c);
    parse_pet      (L, c);
    parse_animation(L, c);
}

static void
finalize_config(Config *c)
{
    if (!c->col_input)      c->col_input      = xstrdup_(c->col_fg);
    if (!c->col_prompt)     c->col_prompt     = xstrdup_(c->col_fg);
    if (!c->col_selection)  c->col_selection  = xstrdup_(c->col_fg);
    if (!c->col_result_alt) c->col_result_alt = xstrdup_(c->col_fg);
    if (!c->cursor_color)   c->cursor_color   = xstrdup_(c->col_fg);
    if (!c->prompt_text)    c->prompt_text    = xstrdup_("");
}

/* ==========================================================================
 *  公共 API
 * ========================================================================== */
static int
config_load(Config *c, const char *path)
{
    if (!path) return -1;

    lua_State *L = luaL_newstate();
    if (!L) { fprintf(stderr, "config: 无法创建 Lua 状态\n"); return -1; }
    luaL_openlibs(L);

    if (luaL_dofile(L, path) != LUA_OK) {
        fprintf(stderr, "config: %s: %s\n", path, lua_tostring(L, -1));
        lua_close(L);
        return -1;
    }
    if (!lua_istable(L, -1)) {
        fprintf(stderr, "config: %s 必须返回一个表\n", path);
        lua_close(L);
        return -1;
    }

    char  *kept_path  = c->path;
    time_t kept_mtime = c->mtime;
    c->path  = NULL;
    c->mtime = 0;
    config_free(c);
    config_defaults(c);
    c->path  = kept_path;
    c->mtime = kept_mtime;

    parse_config(L, c);
    finalize_config(c);

    lua_close(L);
    return 0;
}

static int
config_reload_if_changed(Config *c)
{
    if (!c->path) return 0;
    struct stat st;
    if (stat(c->path, &st) != 0) return 0;
    if (st.st_mtime == c->mtime) return 0;

    if (config_load(c, c->path) == 0) {
        c->mtime = st.st_mtime;
        return 1;
    }
    c->mtime = st.st_mtime;
    return -1;
}

#endif /* DMENU_CONFIG_H */