下面是**完全遵循你刚确认的 DSL 规范**的完整代码，两个文件：`config.h`（header-only，包含所有配置解析）+ `main.c`。

---

## `config.h`

```c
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
    c->enter_ms         = 300;
    c->exit_ms          = 200;
    c->enter_from       = DIR_AUTO;
    c->exit_to          = DIR_AUTO;
    c->enter_distance   = 40;
    c->exit_distance    = 40;
    c->enter_scale      = 0.92;
    c->exit_scale       = 0.92;
    c->opacity_min      = 0.0;
    c->hold_ms          = 40;
    c->enter_easing     = EASE_EMPHASIZED_DECELERATE;
    c->exit_easing      = EASE_EMPHASIZED_ACCELERATE;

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
```

---

## `main.c`

```c
// filename: main.c
// =============================================================================
//  dmenux — 类 Android Material Design 3 动画的 dmenu 扩展
//
//  动画系统说明（Material Design 3 动作规范）
//  ─────────────────────────────────────────────
//  进入 (Enter) — "Emphasized decelerate" 缓动：
//      · 不透明度 opacity_min → 1
//      · 从 enter_from 指定的方向滑入
//      · 缩放 enter_scale → 1.0
//  退出 (Exit) — "Emphasized accelerate" 缓动：
//      · 不透明度 1 → opacity_min
//      · 向 exit_to 指定的方向滑出
//      · 缩放 1.0 → exit_scale
//
//  缩放通过 XRender 的 XRenderSetPictureTransform 实现；若无 XRender
//  支持则自动退化为纯淡入淡出 + 位移（XCopyArea）。
//  进入动画由事件循环驱动（非阻塞）；退出动画为阻塞式。
// =============================================================================

#include <stddef.h>
#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/param.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <ctype.h>
#include <locale.h>
#include <strings.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/extensions/Xinerama.h>
#include <X11/extensions/Xrender.h>

#include <fcntl.h>
#include <sys/file.h>

#include "config.h"

/* =============================================================================
 *  基础工具
 * ============================================================================= */
static void *
ecalloc(size_t nmemb, size_t size)
{
    if (size != 0 && nmemb > SIZE_MAX / size) {
        errno = ENOMEM;
        fprintf(stderr, "ERROR: ecalloc 溢出\n");
        return NULL;
    }
    void *p = calloc(nmemb, size);
    if (!p) fprintf(stderr, "ERROR: calloc: %s", strerror(errno));
    return p;
}

/* =============================================================================
 *  单实例锁
 * ============================================================================= */
static int lock_fd = -1;

static int
acquire_singleton_lock(void)
{
    char lockpath[512], disp[256];
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    const char *display = getenv("DISPLAY");
    size_t j = 0;
    if (!display || !*display) display = "unknown";
    for (size_t i = 0; display[i] && j < sizeof(disp)-1; i++) {
        unsigned char c = (unsigned char)display[i];
        disp[j++] = (isalnum(c)||c=='_'||c=='-'||c=='.') ? (char)c : '_';
    }
    disp[j] = '\0';

    if (runtime && *runtime)
        snprintf(lockpath, sizeof lockpath, "%s/dmenu-%s.lock", runtime, disp);
    else
        snprintf(lockpath, sizeof lockpath, "/tmp/dmenu-%s-%u.lock",
                 disp, (unsigned)getuid());

    lock_fd = open(lockpath, O_RDWR|O_CREAT|O_CLOEXEC, 0600);
    if (lock_fd < 0) {
        fprintf(stderr, "dmenu: 无法打开锁文件 '%s': %s\n",
                lockpath, strerror(errno));
        return -1;
    }
    if (flock(lock_fd, LOCK_EX|LOCK_NB) < 0) {
        if (errno == EWOULDBLOCK) { close(lock_fd); lock_fd = -1; return 1; }
        fprintf(stderr, "dmenu: flock '%s': %s\n", lockpath, strerror(errno));
        close(lock_fd); lock_fd = -1;
        return -1;
    }
    return 0;
}

static void
release_singleton_lock(void)
{
    if (lock_fd >= 0) {
        flock(lock_fd, LOCK_UN);
        close(lock_fd);
        lock_fd = -1;
    }
}

/* =============================================================================
 *  绘图基础 (Drw)
 * ============================================================================= */
typedef struct Fnt {
    Display *dpy;
    unsigned int h;
    XftFont *xfont;
    FcPattern *pattern;
    struct Fnt *next;
} Fnt;

enum { ColFg, ColBg };
typedef XftColor Clr;

typedef struct {
    unsigned int w, h;
    Display *dpy;
    int screen;
    Window root;
    Drawable drawable;
    GC gc;
    Clr *scheme;
    Fnt *fonts;
} Drw;

static Drw *
drw_create(Display *dpy, int screen, Window root, unsigned int w, unsigned int h)
{
    Drw *drw = ecalloc(1, sizeof(Drw));
    drw->dpy = dpy; drw->screen = screen; drw->root = root;
    drw->w = w; drw->h = h;
    drw->drawable = XCreatePixmap(dpy, root, w, h, DefaultDepth(dpy, screen));
    drw->gc = XCreateGC(dpy, root, 0, NULL);
    XSetLineAttributes(dpy, drw->gc, 1, LineSolid, CapButt, JoinMiter);
    return drw;
}

static void
drw_resize(Drw *drw, unsigned int w, unsigned int h)
{
    if (!drw) return;
    drw->w = w; drw->h = h;
    if (drw->drawable) XFreePixmap(drw->dpy, drw->drawable);
    drw->drawable = XCreatePixmap(drw->dpy, drw->root, w, h,
                                  DefaultDepth(drw->dpy, drw->screen));
}

static Fnt *
xfont_create(Drw *drw, const char *fontname, FcPattern *fontpattern)
{
    Fnt *font;
    XftFont *xfont = NULL;
    FcPattern *pattern = NULL;
    if (fontname) {
        if (!(xfont = XftFontOpenName(drw->dpy, drw->screen, fontname))) {
            fprintf(stderr, "无法加载字体 '%s'\n", fontname);
            return NULL;
        }
        pattern = FcNameParse((FcChar8 *)fontname);
    } else if (fontpattern) {
        if (!(xfont = XftFontOpenPattern(drw->dpy, fontpattern))) return NULL;
    } else return NULL;

    font = ecalloc(1, sizeof(Fnt));
    font->xfont = xfont;
    font->pattern = pattern;
    font->h = xfont->ascent + xfont->descent;
    font->dpy = drw->dpy;
    return font;
}

static void
xfont_free(Fnt *font)
{
    if (!font) return;
    if (font->pattern) FcPatternDestroy(font->pattern);
    XftFontClose(font->dpy, font->xfont);
    free(font);
}

static Fnt *
drw_fontset_create(Drw *drw, const char *fonts[], size_t fontcount)
{
    Fnt *cur, *ret = NULL;
    if (!drw || !fonts) return NULL;
    for (size_t i = 1; i <= fontcount; i++) {
        if ((cur = xfont_create(drw, fonts[fontcount - i], NULL))) {
            cur->next = ret;
            ret = cur;
        }
    }
    return (drw->fonts = ret);
}

static void
drw_fontset_free(Fnt *font)
{
    if (font) { drw_fontset_free(font->next); xfont_free(font); }
}

static void
drw_free(Drw *drw)
{
    if (!drw) return;
    XFreePixmap(drw->dpy, drw->drawable);
    XFreeGC(drw->dpy, drw->gc);
    drw_fontset_free(drw->fonts);
    free(drw);
}

/* 去掉 #RRGGBBAA 的 alpha，使 Xft 能解析 */
static void
normalize_color(const char *in, char *out, size_t outsz)
{
    if (!in || !out || outsz < 2) { if (out && outsz) out[0] = '\0'; return; }
    size_t len = strlen(in);
    if (in[0] != '#' || len < 4) { snprintf(out, outsz, "%s", in); return; }
    for (size_t i = 1; i < len; i++)
        if (!isxdigit((unsigned char)in[i])) {
            snprintf(out, outsz, "%s", in); return;
        }
    if (len == 5)      snprintf(out, outsz, "#%c%c%c", in[1],in[2],in[3]);
    else if (len == 9) snprintf(out, outsz, "#%c%c%c%c%c%c",
                                in[1],in[2],in[3],in[4],in[5],in[6]);
    else               snprintf(out, outsz, "%s", in);
}

static void
drw_clr_create(Drw *drw, Clr *dest, const char *clrname)
{
    if (!drw || !dest || !clrname) return;
    char norm[32];
    normalize_color(clrname, norm, sizeof norm);
    if (!XftColorAllocName(drw->dpy, DefaultVisual(drw->dpy, drw->screen),
                           DefaultColormap(drw->dpy, drw->screen),
                           norm, dest))
        fprintf(stderr, "错误：无法分配颜色 '%s'\n", clrname);
}

static Clr *
drw_scm_create(Drw *drw, const char *clrnames[], size_t clrcount)
{
    Clr *ret;
    if (!drw || !clrnames || clrcount < 2 ||
        !(ret = ecalloc(clrcount, sizeof(XftColor)))) return NULL;
    for (size_t i = 0; i < clrcount; i++)
        drw_clr_create(drw, &ret[i], clrnames[i]);
    return ret;
}

static void drw_setscheme(Drw *drw, Clr *scm)   { if (drw) drw->scheme = scm; }

static void
drw_rect(Drw *drw, int x, int y, unsigned int w, unsigned int h, int filled, int invert)
{
    if (!drw || !drw->scheme) return;
    XSetForeground(drw->dpy, drw->gc,
                   invert ? drw->scheme[ColBg].pixel : drw->scheme[ColFg].pixel);
    if (filled) XFillRectangle(drw->dpy, drw->drawable, drw->gc, x, y, w, h);
    else        XDrawRectangle(drw->dpy, drw->drawable, drw->gc, x, y, w-1, h-1);
}

static void
drw_font_getexts(Fnt *font, const char *text, unsigned int len,
                 unsigned int *w, unsigned int *h)
{
    XGlyphInfo ext;
    if (!font || !text) return;
    XftTextExtentsUtf8(font->dpy, font->xfont, (XftChar8 *)text, len, &ext);
    if (w) *w = ext.xOff;
    if (h) *h = font->h;
}

/* =============================================================================
 *  UTF-8 解码
 * ============================================================================= */
#define UTF_INVALID 0xFFFD
static int
utf8decode(const char *s_in, long *u, int *err)
{
    const unsigned char *s = (const unsigned char *)s_in;
    *u = UTF_INVALID; *err = 1;
    if (*s == '\0') return 0;
    if ((s[0] & 0x80) == 0) { *u = s[0]; *err = 0; return 1; }
    if ((s[0] & 0xE0) == 0xC0) {
        if (s[1] == '\0' || (s[1] & 0xC0) != 0x80) return 1;
        *u = ((s[0]&0x1F)<<6) | (s[1]&0x3F);
        if (*u < 0x80) return 1;
        *err = 0; return 2;
    }
    if ((s[0] & 0xF0) == 0xE0) {
        if (s[1] == '\0' || (s[1] & 0xC0) != 0x80) return 1;
        if (s[2] == '\0' || (s[2] & 0xC0) != 0x80) return 2;
        *u = ((s[0]&0x0F)<<12) | ((s[1]&0x3F)<<6) | (s[2]&0x3F);
        if (*u < 0x800) return 1;
        if (*u >= 0xD800 && *u <= 0xDFFF) return 3;
        *err = 0; return 3;
    }
    if ((s[0] & 0xF8) == 0xF0) {
        if (s[1] == '\0' || (s[1] & 0xC0) != 0x80) return 1;
        if (s[2] == '\0' || (s[2] & 0xC0) != 0x80) return 2;
        if (s[3] == '\0' || (s[3] & 0xC0) != 0x80) return 3;
        *u = ((s[0]&0x07)<<18) | ((s[1]&0x3F)<<12) |
             ((s[2]&0x3F)<<6)  |  (s[3]&0x3F);
        if (*u < 0x10000 || *u > 0x10FFFF) return 1;
        *err = 0; return 4;
    }
    return 1;
}

/* =============================================================================
 *  文本渲染（含 Xft 字体回退）
 * ============================================================================= */
static unsigned int drw_fontset_getwidth(Drw *drw, const char *text);

static int
drw_text(Drw *drw, int x, int y, unsigned int w, unsigned int h,
         unsigned int lpad, const char *text, int invert)
{
    int ty, ellipsis_x = 0;
    unsigned int tmpw, ew, ellipsis_w = 0, ellipsis_len, hash, h0, h1;
    XftDraw *d = NULL;
    Fnt *usedfont, *curfont, *nextfont;
    int utf8strlen, utf8charlen, utf8err, render = x||y||w||h;
    long utf8codepoint = 0;
    const char *utf8str;
    FcCharSet *fccharset;
    FcPattern *fcpattern, *match;
    XftResult result;
    int charexists = 0, overflow = 0;
    static unsigned int nomatches[128], ellipsis_width, invalid_width;
    static const char invalid[] = "?";
    if (!drw || (render && (!drw->scheme || !w)) || !text || !drw->fonts)
        return 0;
    if (!render) { w = invert ? invert : ~invert; }
    else {
        XSetForeground(drw->dpy, drw->gc,
                       drw->scheme[invert ? ColFg : ColBg].pixel);
        XFillRectangle(drw->dpy, drw->drawable, drw->gc, x, y, w, h);
        if (w < lpad) return x + w;
        d = XftDrawCreate(drw->dpy, drw->drawable,
                          DefaultVisual(drw->dpy, drw->screen),
                          DefaultColormap(drw->dpy, drw->screen));
        x += lpad; w -= lpad;
    }
    usedfont = drw->fonts;
    if (!ellipsis_width && render) ellipsis_width = drw_fontset_getwidth(drw, "...");
    if (!invalid_width && render) invalid_width = drw_fontset_getwidth(drw, invalid);

    while (1) {
        ew = ellipsis_len = utf8err = utf8charlen = utf8strlen = 0;
        utf8str = text; nextfont = NULL;
        while (*text) {
            utf8charlen = utf8decode(text, &utf8codepoint, &utf8err);
            for (curfont = drw->fonts; curfont; curfont = curfont->next) {
                charexists = charexists ||
                             XftCharExists(drw->dpy, curfont->xfont, utf8codepoint);
                if (charexists) {
                    drw_font_getexts(curfont, text, utf8charlen, &tmpw, NULL);
                    if (ew + ellipsis_width <= w) {
                        ellipsis_x = x + ew; ellipsis_w = w - ew;
                        ellipsis_len = utf8strlen;
                    }
                    if (ew + tmpw > w) {
                        overflow = 1;
                        if (!render) x += tmpw;
                        else utf8strlen = ellipsis_len;
                    } else if (curfont == usedfont) {
                        text += utf8charlen;
                        utf8strlen += utf8err ? 0 : utf8charlen;
                        ew += utf8err ? 0 : tmpw;
                    } else nextfont = curfont;
                    break;
                }
            }
            if (overflow || !charexists || nextfont || utf8err) break;
            else charexists = 0;
        }
        if (utf8strlen) {
            if (render) {
                ty = y + (h - usedfont->h)/2 + usedfont->xfont->ascent;
                XftDrawStringUtf8(d, &drw->scheme[invert ? ColBg : ColFg],
                                  usedfont->xfont, x, ty,
                                  (XftChar8 *)utf8str, utf8strlen);
            }
            x += ew; w -= ew;
        }
        if (utf8err && (!render || invalid_width < w)) {
            if (render) drw_text(drw, x, y, w, h, 0, invalid, invert);
            x += invalid_width; w -= invalid_width;
        }
        if (render && overflow)
            drw_text(drw, ellipsis_x, y, ellipsis_w, h, 0, "...", invert);
        if (!*text || overflow) break;
        else if (nextfont) { charexists = 0; usedfont = nextfont; }
        else {
            charexists = 1;
            hash = (unsigned)utf8codepoint;
            hash = ((hash>>16)^hash) * 0x21F0AAAD;
            hash = ((hash>>15)^hash) * 0xD35A2D97;
            size_t nlen = sizeof(nomatches)/sizeof(nomatches[0]);
            h0 = ((hash>>15)^hash) % nlen;
            h1 = (hash>>17) % nlen;
            if (nomatches[h0] == (unsigned)utf8codepoint ||
                nomatches[h1] == (unsigned)utf8codepoint) goto no_match;
            fccharset = FcCharSetCreate();
            FcCharSetAddChar(fccharset, utf8codepoint);
            fcpattern = FcPatternDuplicate(drw->fonts->pattern);
            FcPatternAddCharSet(fcpattern, FC_CHARSET, fccharset);
            FcPatternAddBool(fcpattern, FC_SCALABLE, FcTrue);
            FcConfigSubstitute(NULL, fcpattern, FcMatchPattern);
            FcDefaultSubstitute(fcpattern);
            match = XftFontMatch(drw->dpy, drw->screen, fcpattern, &result);
            FcCharSetDestroy(fccharset); FcPatternDestroy(fcpattern);
            if (match) {
                usedfont = xfont_create(drw, NULL, match);
                if (usedfont && XftCharExists(drw->dpy, usedfont->xfont, utf8codepoint)) {
                    for (curfont = drw->fonts; curfont->next; curfont = curfont->next);
                    curfont->next = usedfont;
                } else {
                    xfont_free(usedfont);
                    nomatches[nomatches[h0] ? h1 : h0] = (unsigned)utf8codepoint;
                no_match:
                    usedfont = drw->fonts;
                }
            }
        }
    }
    if (d) XftDrawDestroy(d);
    return x + (render ? w : 0);
}

static unsigned int
drw_fontset_getwidth(Drw *drw, const char *text)
{
    if (!drw || !drw->fonts || !text) return 0;
    return drw_text(drw, 0, 0, 0, 0, 0, text, 0);
}

static void
drw_map(Drw *drw, Window win, int x, int y, unsigned int w, unsigned int h)
{
    if (!drw) return;
    XCopyArea(drw->dpy, drw->drawable, win, drw->gc, x, y, w, h, x, y);
    XSync(drw->dpy, False);
}

static unsigned int
drw_fontset_getwidth_clamp(Drw *drw, const char *text, unsigned int n)
{
    unsigned int tmp = 0;
    if (drw && drw->fonts && text && n)
        tmp = drw_text(drw, 0, 0, 0, 0, 0, text, n);
    return MIN(n, tmp);
}

/* =============================================================================
 *  全局状态 / 色板
 * ============================================================================= */
#define INTERSECT(x,y,w,h,r) (MAX(0, MIN((x)+(w),(r).x_org+(r).width)-MAX((x),(r).x_org)) \
                             * MAX(0, MIN((y)+(h),(r).y_org+(r).height)-MAX((y),(r).y_org)))
#define TEXTW(X) (drw_fontset_getwidth(drw, (X)) + lrpad)

enum {
    SchemeNorm,
    SchemeSel,
    SchemeOut,
    SchemeAlt,
    SchemePrompt,
    SchemeCursor,
    SchemeLast,
};

struct item {
    char *text;
    struct item *left, *right;
    int out;
};

static char text[BUFSIZ] = "";
static char *embed;
static int bh;
static unsigned int mw, mh;
static unsigned int inputw = 0, promptw;
static int lrpad;
static size_t cursor;
static struct item *items = NULL;
static struct item *matches, *matchend, *prev, *curr, *next, *sel;
static int mon = -1, screen;
static Atom clip, utf8, wm_opacity;
static Display *dpy;
static Window root, parentwin, win;
static XIC xic;
static Drw *drw;
static Clr *scheme[SchemeLast];

/* XRender（缩放用） */
static int  xrender_ok = 0;
static int  xrender_event_base = 0, xrender_error_base = 0;
static XRenderPictFormat *xr_format = NULL;

static int (*fstrncmp)(const char *, const char *, size_t) = strncmp;
static char *(*fstrstr)(const char *, const char *) = strstr;

/* 命令行覆盖 */
static int          cli_lines = -1;
static const char  *cli_prompt = NULL;
static const char  *cli_font = NULL;
static const char  *cli_bg = NULL, *cli_fg = NULL, *cli_sb = NULL, *cli_sf = NULL;
static int          cli_topbar = -1;
static int          cli_centered = -1;
static int          cli_case_insensitive = 0;

/* 选区状态 */
static size_t sel_anchor = 0, sel_start = 0, sel_end = 0;
static int have_sel = 0, selecting = 0;
static int text_x_origin = 0;
static Time last_click_time = 0;
static int last_click_x = 0;
static int click_count = 0;
static size_t input_scroll = 0;

/* 剪贴板 */
static char *clipboard_data = NULL;
static size_t clipboard_len = 0;

/* 前向声明 */
static void match(void);
static void drawmenu(void);
static void cleanup(int code) __attribute__((noreturn));

/* =============================================================================
 *  动画引擎（Material Design 3 规范 + 方向性滑入 / 滑出）
 * ============================================================================= */

typedef struct {
    int    active;
    int    is_exit;
    double start_sec;
    double duration_sec;

    double op_from, op_to;
    double sc_from, sc_to;
    double dx_from, dx_to;    /* 水平位移（dx > 0 = 内容在起始时被推到左边） */
    double dy_from, dy_to;    /* 纵向位移（dy > 0 = 内容在起始时被推到上边） */

    EasingCurve easing;
} Animation;

static Animation anim = {0};

/* 单调时钟（秒，浮点） */
static double
now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* 三次贝塞尔 */
static double
bezier_axis(double t, double a1, double a2)
{
    double mt = 1.0 - t;
    return 3.0 * mt * mt * t * a1 + 3.0 * mt * t * t * a2 + t * t * t;
}

static double
bezier_axis_deriv(double t, double a1, double a2)
{
    double mt = 1.0 - t;
    return 3.0 * mt * mt * a1 + 6.0 * mt * t * (a2 - a1) + 3.0 * t * t * (1.0 - a2);
}

static double
cubic_bezier_solve(double x1, double y1, double x2, double y2, double x)
{
    if (x <= 0) return 0.0;
    if (x >= 1) return 1.0;
    double t = x;
    for (int i = 0; i < 12; i++) {
        double xn = bezier_axis(t, x1, x2) - x;
        double d  = bezier_axis_deriv(t, x1, x2);
        if (fabs(d) < 1e-7) break;
        t -= xn / d;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
    }
    return bezier_axis(t, y1, y2);
}

static double
apply_easing(EasingCurve e, double x)
{
    switch (e) {
    case EASE_STANDARD:              return cubic_bezier_solve(0.2, 0.0, 0.0, 1.0, x);
    case EASE_EMPHASIZED_DECELERATE: return cubic_bezier_solve(0.05, 0.7, 0.1, 1.0, x);
    case EASE_EMPHASIZED_ACCELERATE: return cubic_bezier_solve(0.3, 0.0, 0.8, 0.15, x);
    case EASE_DECELERATE:            return cubic_bezier_solve(0.0, 0.0, 0.2, 1.0, x);
    case EASE_ACCELERATE:            return cubic_bezier_solve(0.4, 0.0, 1.0, 1.0, x);
    case EASE_LINEAR:                return x;
    }
    return x;
}

/* 把方向枚举转换为 (sx, sy) 符号向量。
 *
 *  约定（配合 blit_animated 中的变换）：
 *      dx > 0  → 内容在起始位置被推向左边（视觉上从右侧进入）
 *      dx < 0  → 内容被推向右边（视觉上从左侧进入）
 *      dy > 0  → 内容被推向上方（视觉上从下方进入）
 *      dy < 0  → 内容被推向下方（视觉上从上方进入）
 *
 *  例如 enter_from = "left"（从左侧进入）→ sx < 0 → 起始时内容被推到右边
 *  （屏幕右边），然后向左滑到中央。
 */
static void
direction_to_sign(Direction d, double *sx, double *sy)
{
    const double R = 0.7071067811865476; /* 1/sqrt(2)，对角线单位化 */
    switch (d) {
    case DIR_CENTER:       *sx =  0;    *sy =  0;    break;
    case DIR_TOP:          *sx =  0;    *sy = -1;    break; /* 从上方 → 起始被推到下方 */
    case DIR_BOTTOM:       *sx =  0;    *sy =  1;    break; /* 从下方 → 起始被推到上方 */
    case DIR_LEFT:         *sx = -1;    *sy =  0;    break; /* 从左侧 → 起始被推到右侧 */
    case DIR_RIGHT:        *sx =  1;    *sy =  0;    break; /* 从右侧 → 起始被推到左侧 */
    case DIR_TOP_LEFT:     *sx = -R;    *sy = -R;    break;
    case DIR_TOP_RIGHT:    *sx =  R;    *sy = -R;    break;
    case DIR_BOTTOM_LEFT:  *sx = -R;    *sy =  R;    break;
    case DIR_BOTTOM_RIGHT: *sx =  R;    *sy =  R;    break;
    default:               *sx =  0;    *sy =  0;    break;
    }
}

/* 由 anchor 推导默认方向 */
static Direction
auto_direction_from_anchor(void)
{
    switch (cfg.anchor) {
    case ANCHOR_TOP:          return DIR_TOP;
    case ANCHOR_BOTTOM:       return DIR_BOTTOM;
    case ANCHOR_LEFT:         return DIR_LEFT;
    case ANCHOR_RIGHT:        return DIR_RIGHT;
    case ANCHOR_TOP_LEFT:     return DIR_TOP_LEFT;
    case ANCHOR_TOP_RIGHT:    return DIR_TOP_RIGHT;
    case ANCHOR_BOTTOM_LEFT:  return DIR_BOTTOM_LEFT;
    case ANCHOR_BOTTOM_RIGHT: return DIR_BOTTOM_RIGHT;
    case ANCHOR_CENTER:       return DIR_CENTER;
    }
    return DIR_CENTER;
}

/* 设置窗口不透明度（_NET_WM_WINDOW_OPACITY） */
static void
set_opacity(double alpha)
{
    if (alpha < 0) alpha = 0;
    if (alpha > 1) alpha = 1;
    unsigned long op = (unsigned long)(alpha * 0xffffffffUL);
    XChangeProperty(dpy, win, wm_opacity, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)&op, 1);
}

/* 把 pixmap 内容以给定 不透明度 / 缩放 / 水平位移 / 纵向位移 输出到窗口。
 * 若无 XRender 支持，则自动降级为纯淡入淡出 + 位移（XCopyArea）。 */
static void
blit_animated(double opacity, double scale, double dx, double dy)
{
    set_opacity(opacity);
    if (scale < 0.01) scale = 0.01;

    if (xrender_ok && xr_format) {
        /* XRender 变换：src = M * dst
         *   src.x = inv * dst.x + tx
         *   src.y = inv * dst.y + ty
         * 其中 inv = 1/scale
         *      tx  = cx * (1 - inv) + dx * inv
         *      ty  = cy * (1 - inv) + dy * inv
         * 含义：
         *    dx > 0 → 内容在目标位置被推向左边（视觉上从右侧进入）
         *    dy > 0 → 内容被推向上方（视觉上从下方进入）
         */
        double cx = mw / 2.0, cy = mh / 2.0;
        double inv = 1.0 / scale;
        double tx  = cx * (1.0 - inv) + dx * inv;
        double ty  = cy * (1.0 - inv) + dy * inv;

        Picture src = XRenderCreatePicture(dpy, drw->drawable, xr_format, 0, NULL);
        Picture dst = XRenderCreatePicture(dpy, win,           xr_format, 0, NULL);

        XTransform xform = {{
            { (int)(inv * 65536.0), 0,                     (int)(tx * 65536.0) },
            { 0,                    (int)(inv * 65536.0), (int)(ty * 65536.0) },
            { 0,                    0,                     65536               }
        }};
        XRenderSetPictureTransform(dpy, src, &xform);
        XRenderSetPictureFilter(dpy, src, FilterBilinear, NULL, 0);
        XRenderComposite(dpy, PictOpSrc, src, None, dst,
                         0, 0, 0, 0, 0, 0, mw, mh);

        XRenderFreePicture(dpy, src);
        XRenderFreePicture(dpy, dst);
    } else {
        /* 无 XRender：忽略缩放，只做 (dx, dy) 整数位移 */
        int idx = (int)dx, idy = (int)dy;

        /* 用底色清屏（位移后会露出边缘） */
        XSetForeground(dpy, drw->gc, scheme[SchemeNorm][ColBg].pixel);
        XFillRectangle(dpy, win, drw->gc, 0, 0, mw, mh);

        int dst_x = idx;
        int dst_y = idy;
        int src_x = 0;
        int src_y = 0;
        unsigned int cw = mw;
        unsigned int ch = mh;

        if (dst_x < 0) { src_x = -dst_x; cw -= src_x; dst_x = 0; }
        if (dst_y < 0) { src_y = -dst_y; ch -= src_y; dst_y = 0; }
        if (dst_x + (int)cw > (int)mw) cw = mw - dst_x;
        if (dst_y + (int)ch > (int)mh) ch = mh - dst_y;

        if (cw > 0 && ch > 0)
            XCopyArea(dpy, drw->drawable, win, drw->gc,
                      src_x, src_y, cw, ch, dst_x, dst_y);
    }
    XFlush(dpy);
}

static void
anim_get_state(double t, double *op, double *sc, double *dx, double *dy)
{
    double e = apply_easing(anim.easing, t);
    *op = anim.op_from + (anim.op_to - anim.op_from) * e;
    *sc = anim.sc_from + (anim.sc_to - anim.sc_from) * e;
    *dx = anim.dx_from + (anim.dx_to - anim.dx_from) * e;
    *dy = anim.dy_from + (anim.dy_to - anim.dy_from) * e;
}

/* 启动动画：is_exit = 0 进入，1 退出 */
static void
anim_start(int is_exit)
{
    if (!cfg.animation) { anim.active = 0; return; }

    Direction dir;
    int       distance;

    if (!is_exit) {
        dir = (cfg.enter_from == DIR_AUTO)
              ? auto_direction_from_anchor()
              : cfg.enter_from;
        distance = cfg.enter_distance > 0 ? cfg.enter_distance : 40;
    } else {
        Direction d = cfg.exit_to;
        if (d == DIR_AUTO) {
            d = (cfg.enter_from == DIR_AUTO)
                ? auto_direction_from_anchor()
                : cfg.enter_from;
        }
        dir = d;
        distance = cfg.exit_distance > 0 ? cfg.exit_distance : 40;
    }

    double sx = 0, sy = 0;
    direction_to_sign(dir, &sx, &sy);

    anim.active       = 1;
    anim.is_exit      = is_exit;
    anim.start_sec    = now_sec();
    anim.duration_sec = (is_exit ? cfg.exit_ms : cfg.enter_ms) / 1000.0;
    if (anim.duration_sec <= 0) anim.duration_sec = 0.001;

    if (!is_exit) {
        anim.easing  = cfg.enter_easing;
        anim.op_from = cfg.opacity_min;
        anim.op_to   = 1.0;
        anim.sc_from = cfg.enter_scale;
        anim.sc_to   = 1.0;
        anim.dx_from = sx * distance;
        anim.dx_to   = 0.0;
        anim.dy_from = sy * distance;
        anim.dy_to   = 0.0;
    } else {
        anim.easing  = cfg.exit_easing;
        anim.op_from = 1.0;
        anim.op_to   = cfg.opacity_min;
        anim.sc_from = 1.0;
        anim.sc_to   = cfg.exit_scale;
        anim.dx_from = 0.0;
        anim.dx_to   = sx * distance;
        anim.dy_from = 0.0;
        anim.dy_to   = sy * distance;
    }

    double op, sc, dx, dy;
    anim_get_state(0.0, &op, &sc, &dx, &dy);
    blit_animated(op, sc, dx, dy);
}

static int
anim_tick(void)
{
    if (!anim.active) return 0;

    double t = (now_sec() - anim.start_sec) / anim.duration_sec;
    double op, sc, dx, dy;
    if (t >= 1.0) {
        anim_get_state(1.0, &op, &sc, &dx, &dy);
        blit_animated(op, sc, dx, dy);
        anim.active = 0;
        return 0;
    }
    anim_get_state(t, &op, &sc, &dx, &dy);
    blit_animated(op, sc, dx, dy);
    return 1;
}

static int
anim_next_timeout_us(void)
{
    if (!anim.active) return -1;
    double t = (now_sec() - anim.start_sec) / anim.duration_sec;
    double remaining = (1.0 - t) * anim.duration_sec;
    if (remaining <= 0) return 0;
    int us = (int)(remaining * 1e6);
    if (us > 16000) us = 16000;
    if (us < 1000)  us = 1000;
    return us;
}

static void
anim_run_exit_blocking(void)
{
    if (!cfg.animation) return;

    if (cfg.hold_ms > 0) {
        struct timespec ts = {
            .tv_sec  = cfg.hold_ms / 1000,
            .tv_nsec = (cfg.hold_ms % 1000) * 1000000L
        };
        nanosleep(&ts, NULL);
    }

    anim_start(1);
    while (anim.active) {
        anim_tick();
        struct timespec ts = { .tv_sec = 0, .tv_nsec = 8000000 };
        nanosleep(&ts, NULL);
    }
}

/* =============================================================================
 *  清理
 * ============================================================================= */
static void
cleanup(int code)
{
    if (win && cfg.animation) anim_run_exit_blocking();

    XUngrabKeyboard(dpy, CurrentTime);
    for (int i = 0; i < SchemeLast; i++) if (scheme[i]) free(scheme[i]);
    for (size_t i = 0; items && items[i].text; ++i) free(items[i].text);
    free(items);
    free(clipboard_data);
    drw_free(drw);
    XSync(dpy, False);
    XCloseDisplay(dpy);
    config_free(&cfg);
    release_singleton_lock();
    exit(code);
}

/* =============================================================================
 *  辅助
 * ============================================================================= */
static int
effective_lines(void)
{
    return cli_lines >= 0 ? cli_lines : cfg.num_results;
}

static unsigned int
textw_clamp(const char *str, unsigned int n)
{
    unsigned int w = drw_fontset_getwidth_clamp(drw, str, n) + lrpad;
    return MIN(w, n);
}

static unsigned int
textw_prefix(const char *s, size_t n)
{
    char buf[BUFSIZ];
    if (n >= sizeof(buf)) n = sizeof(buf) - 1;
    memcpy(buf, s, n); buf[n] = '\0';
    return drw_fontset_getwidth(drw, buf);
}

static void clear_sel(void) { have_sel = 0; sel_anchor = cursor;
                              sel_start = sel_end = cursor; }
static void update_sel(void)
{
    sel_start = MIN(sel_anchor, cursor);
    sel_end   = MAX(sel_anchor, cursor);
    have_sel  = (sel_start != sel_end);
}

static size_t
pixel_to_cursor(int px)
{
    if (px <= 0) return input_scroll;
    unsigned int base = textw_prefix(text, input_scroll);
    int target = px + (int)base;
    size_t i = input_scroll, n = strlen(text);
    unsigned int prev_w = base;
    while (i < n) {
        long cp; int err;
        int clen = utf8decode(text + i, &cp, &err);
        if (clen <= 0) clen = 1;
        size_t b = i + clen;
        unsigned int w = textw_prefix(text, b);
        if ((int)w > target)
            return (target - (int)prev_w < (int)w - target) ? i : b;
        prev_w = w; i = b;
    }
    return n;
}

static const char *worddelims = " /?\"&[](){}<>|;:,.!@#$%^&*~";

static void
select_word_at(size_t pos)
{
    size_t n = strlen(text);
    if (pos > n) pos = n;
    size_t start = pos, end = pos;
    while (start > 0 && !strchr(worddelims, text[start - 1])) start--;
    while (end < n && !strchr(worddelims, text[end])) end++;
    sel_anchor = start; cursor = end;
    sel_start = start; sel_end = end; have_sel = (start != end);
}
static void
select_all_text(void)
{
    sel_anchor = 0; cursor = strlen(text);
    sel_start = 0; sel_end = cursor; have_sel = (sel_start != sel_end);
}
static void
delete_selection(void)
{
    if (!have_sel) return;
    memmove(text + sel_start, text + sel_end, strlen(text) - sel_end + 1);
    cursor = sel_start; clear_sel(); match();
}
static void
copy_selection(Atom selection)
{
    if (!have_sel) return;
    size_t len = sel_end - sel_start;
    free(clipboard_data);
    clipboard_data = malloc(len + 1);
    if (!clipboard_data) return;
    memcpy(clipboard_data, text + sel_start, len);
    clipboard_data[len] = '\0';
    clipboard_len = len;
    XSetSelectionOwner(dpy, selection, win, CurrentTime);
}
static void cut_selection(void)     { copy_selection(clip); delete_selection(); }
static void request_paste(Atom s)   { XConvertSelection(dpy, s, utf8, utf8, win, CurrentTime); }

static void
appenditem(struct item *item, struct item **list, struct item **last)
{
    if (*last) (*last)->right = item; else *list = item;
    item->left = *last; item->right = NULL; *last = item;
}

static void
calcoffsets(void)
{
    unsigned int i = 0, n;
    int lines = effective_lines();
    if (lines > 0) n = lines * (unsigned int)bh;
    else n = mw - (promptw + inputw + TEXTW("<") + TEXTW(">"));
    for (i = 0, next = curr; next; next = next->right) {
        i += (lines > 0) ? (unsigned int)bh : textw_clamp(next->text, n);
        if (i > n) break;
    }
    for (i = 0, prev = curr; prev && prev->left; prev = prev->left) {
        i += (lines > 0) ? (unsigned int)bh : textw_clamp(prev->left->text, n);
        if (i > n) break;
    }
}

/* =============================================================================
 *  配色方案
 * ============================================================================= */
static void
build_schemes(void)
{
    for (int i = 0; i < SchemeLast; i++) if (scheme[i]) { free(scheme[i]); scheme[i] = NULL; }
    const char *n[2]  = { cfg.col_fg, cfg.col_bg };
    const char *s[2]  = { cfg.col_selection, cfg.col_selection_bg };
    const char *o[2]  = { cfg.col_bg, cfg.col_out };
    const char *a[2]  = { cfg.col_result_alt, cfg.col_result_alt_bg };
    const char *p[2]  = { cfg.col_prompt, cfg.col_prompt_bg };
    const char *cu[2] = { cfg.cursor_color, cfg.col_bg };
    scheme[SchemeNorm]   = drw_scm_create(drw, n, 2);
    scheme[SchemeSel]    = drw_scm_create(drw, s, 2);
    scheme[SchemeOut]    = drw_scm_create(drw, o, 2);
    scheme[SchemeAlt]    = drw_scm_create(drw, a, 2);
    scheme[SchemePrompt] = drw_scm_create(drw, p, 2);
    scheme[SchemeCursor] = drw_scm_create(drw, cu, 2);
}

/* =============================================================================
 *  绘制单项
 * ============================================================================= */
static int
drawitem(struct item *item, int x, int y, int w)
{
    if (item == sel)    drw_setscheme(drw, scheme[SchemeSel]);
    else if (item->out) drw_setscheme(drw, scheme[SchemeOut]);
    else                drw_setscheme(drw, scheme[SchemeNorm]);
    return drw_text(drw, x, y, w, bh, lrpad / 2, item->text, 0);
}

/* =============================================================================
 *  输入框：水平滚动 + 选区 + 光标
 * ============================================================================= */
static void
scroll_to_cursor(unsigned int avail)
{
    if (avail == 0) return;
    size_t n = strlen(text);
    if (input_scroll > n) input_scroll = 0;
    while (input_scroll < n && (text[input_scroll] & 0xc0) == 0x80) input_scroll++;
    if (cursor < input_scroll) {
        input_scroll = cursor;
        while (input_scroll < n && (text[input_scroll] & 0xc0) == 0x80) input_scroll++;
        return;
    }
    unsigned int base = textw_prefix(text, input_scroll);
    unsigned int cx = textw_prefix(text, cursor) - base;
    unsigned int margin = 6;
    if (cx + margin <= avail) return;
    while (input_scroll < cursor) {
        long cp; int err;
        int clen = utf8decode(text + input_scroll, &cp, &err);
        if (clen <= 0) clen = 1;
        input_scroll += clen;
        base = textw_prefix(text, input_scroll);
        cx = textw_prefix(text, cursor) - base;
        if (cx + margin <= avail) break;
    }
}

static void
draw_input(int ax, int aw)
{
    if (aw <= 0) return;
    int pad = lrpad / 2;
    int text_x = ax + pad;
    int text_w = aw - pad;
    if (text_w <= 0) return;
    text_x_origin = text_x;
    scroll_to_cursor((unsigned)text_w);

    size_t n = strlen(text);
    if (input_scroll > n) input_scroll = 0;
    while (input_scroll < n && (text[input_scroll] & 0xc0) == 0x80) input_scroll++;

    /* 空输入时显示占位符 */
    if (n == 0 && cfg.placeholder_text && *cfg.placeholder_text) {
        if (cfg.col_placeholder) {
            Clr ph[2];
            drw_clr_create(drw, &ph[0], cfg.col_placeholder);
            drw_clr_create(drw, &ph[1], cfg.col_bg);
            Clr *saved = scheme[SchemePrompt];
            scheme[SchemePrompt] = ph;
            drw_setscheme(drw, scheme[SchemePrompt]);
            drw_text(drw, text_x, 0, text_w, bh, 0, cfg.placeholder_text, 0);
            scheme[SchemePrompt] = saved;
        }
        if (!have_sel && cursor == 0) {
            drw_setscheme(drw, scheme[SchemeCursor]);
            int th = cfg.cursor_thickness > 0 ? cfg.cursor_thickness : 2;
            int cy = (cfg.cursor_style == CURSOR_UNDERSCORE) ? bh - 2 - th : 2;
            int ch = (cfg.cursor_style == CURSOR_UNDERSCORE) ? th        : bh - 4;
            drw_rect(drw, text_x, cy, th, ch, 1, 0);
        }
        return;
    }

    size_t vis_start = input_scroll, vis_end = vis_start;
    unsigned int base_w = textw_prefix(text, vis_start);
    unsigned int total_w = textw_prefix(text, n) - base_w;
    if ((int)total_w <= text_w) vis_end = n;
    else {
        while (vis_end < n) {
            long cp; int err;
            int clen = utf8decode(text + vis_end, &cp, &err);
            if (clen <= 0) clen = 1;
            size_t b = vis_end + clen;
            unsigned int w = textw_prefix(text, b) - base_w;
            if ((int)w > text_w) break;
            vis_end = b;
        }
    }

    int has_hl = have_sel && (sel_end > vis_start) && (sel_start < vis_end);
    size_t hl_s = has_hl ? MAX(sel_start, vis_start) : vis_start;
    size_t hl_e = has_hl ? MIN(sel_end,   vis_end)   : vis_start;
    unsigned int x_hs = has_hl ? (textw_prefix(text, hl_s) - base_w) : 0;
    unsigned int x_he = has_hl ? (textw_prefix(text, hl_e) - base_w) : 0;
    unsigned int x_end = textw_prefix(text, vis_end) - base_w;

    drw_setscheme(drw, scheme[SchemeNorm]);
    if (hl_s > vis_start) {
        char buf[BUFSIZ];
        size_t len = MIN(hl_s - vis_start, sizeof(buf) - 1);
        memcpy(buf, text + vis_start, len); buf[len] = '\0';
        drw_text(drw, text_x, 0, x_hs, bh, 0, buf, 0);
    }
    if (has_hl && hl_e > hl_s) {
        drw_setscheme(drw, scheme[SchemeSel]);
        char buf[BUFSIZ];
        size_t len = MIN(hl_e - hl_s, sizeof(buf) - 1);
        memcpy(buf, text + hl_s, len); buf[len] = '\0';
        drw_text(drw, text_x + (int)x_hs, 0, x_he - x_hs, bh, 0, buf, 0);
    }
    drw_setscheme(drw, scheme[SchemeNorm]);
    {
        size_t s3 = has_hl ? hl_e : vis_start;
        if (vis_end > s3) {
            char buf[BUFSIZ];
            size_t len = MIN(vis_end - s3, sizeof(buf) - 1);
            memcpy(buf, text + s3, len); buf[len] = '\0';
            unsigned int sx = has_hl ? x_he : 0;
            drw_text(drw, text_x + (int)sx, 0, x_end - sx, bh, 0, buf, 0);
        }
    }
    if (!have_sel && cursor >= vis_start && cursor <= vis_end) {
        unsigned int cx = textw_prefix(text, cursor) - base_w;
        if ((int)cx < text_w) {
            drw_setscheme(drw, scheme[SchemeCursor]);
            int th = cfg.cursor_thickness > 0 ? cfg.cursor_thickness : 2;
            int cy = 2, ch = bh - 4;
            if (cfg.cursor_style == CURSOR_UNDERSCORE) { cy = bh - 2 - th; ch = th; }
            drw_rect(drw, text_x + (int)cx, cy, th, ch, 1, 0);
        }
    }
}

/* =============================================================================
 *  整体绘制
 * ============================================================================= */
static void
drawmenu(void)
{
    struct item *item;
    int x = 0, y = 0;
    unsigned int w;
    int lines = effective_lines();

    drw_setscheme(drw, scheme[SchemeNorm]);
    drw_rect(drw, 0, 0, mw, mh, 1, 1);

    const char *prompt = cli_prompt ? cli_prompt : cfg.prompt_text;
    if (prompt && *prompt) {
        drw_setscheme(drw, scheme[SchemePrompt]);
        x = drw_text(drw, x, 0, promptw, bh, lrpad / 2, prompt, 0);
    }

    w = (lines > 0 || !matches) ? mw - (unsigned int)x : inputw;

    drw_setscheme(drw, scheme[SchemeNorm]);
    drw_rect(drw, x, 0, w, bh, 1, 1);
    draw_input(x, (int)w);

    if (lines > 0) {
        for (item = curr; item != next; item = item->right)
            drawitem(item, x, y += bh, mw - x);
    } else if (matches) {
        x += inputw;
        w = TEXTW("<");
        if (curr->left) {
            drw_setscheme(drw, scheme[SchemeNorm]);
            drw_text(drw, x, 0, w, bh, lrpad / 2, "<", 0);
        }
        x += w;
        int idx = 0;
        for (item = curr; item != next; item = item->right, idx++) {
            if ((idx & 1) && item != sel)
                drw_setscheme(drw, scheme[SchemeAlt]);
            x = drawitem(item, x, 0, textw_clamp(item->text, mw - x - TEXTW(">")));
        }
        if (next) {
            w = TEXTW(">");
            drw_setscheme(drw, scheme[SchemeNorm]);
            drw_text(drw, mw - w, 0, w, bh, lrpad / 2, ">", 0);
        }
    }

    /* 若动画正在运行，只更新 pixmap，让动画引擎负责最终合成 */
    if (anim.active) {
        return;
    }
    drw_map(drw, win, 0, 0, mw, mh);
}

/* =============================================================================
 *  焦点辅助
 * ============================================================================= */
static void
grabfocus(void)
{
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 10000000 };
    Window fw; int i, rw;
    for (i = 0; i < 100; ++i) {
        XGetInputFocus(dpy, &fw, &rw);
        if (fw == win) return;
        XSetInputFocus(dpy, win, RevertToParent, CurrentTime);
        nanosleep(&ts, NULL);
    }
    fprintf(stderr, "无法获取焦点\n");
}

static void
grabkeyboard(void)
{
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 1000000 };
    if (embed) return;
    for (int i = 0; i < 1000; i++) {
        if (XGrabKeyboard(dpy, DefaultRootWindow(dpy), True,
                          GrabModeAsync, GrabModeAsync, CurrentTime) == GrabSuccess)
            return;
        nanosleep(&ts, NULL);
    }
    fprintf(stderr, "无法抓取键盘\n");
}

/* =============================================================================
 *  匹配
 * ============================================================================= */
static void
match(void)
{
    static char **tokv = NULL;
    static int tokn = 0;
    char buf[sizeof text], *s;
    int i, tokc = 0;
    size_t len, textsize;
    struct item *item, *lprefix, *lsubstr, *prefixend, *substrend;
    strcpy(buf, text);
    for (s = strtok(buf, " "); s; tokv[tokc - 1] = s, s = strtok(NULL, " "))
        if (++tokc > tokn && !(tokv = realloc(tokv, ++tokn * sizeof *tokv)))
            fprintf(stderr, "realloc 失败\n");
    len = tokc ? strlen(tokv[0]) : 0;
    matches = lprefix = lsubstr = matchend = prefixend = substrend = NULL;
    textsize = strlen(text) + 1;
    for (item = items; item && item->text; item++) {
        for (i = 0; i < tokc; i++)
            if (!fstrstr(item->text, tokv[i])) break;
        if (i != tokc) continue;
        if (!tokc || !fstrncmp(text, item->text, textsize))
            appenditem(item, &matches, &matchend);
        else if (!fstrncmp(tokv[0], item->text, len))
            appenditem(item, &lprefix, &prefixend);
        else
            appenditem(item, &lsubstr, &substrend);
    }
    if (lprefix) {
        if (matches) { matchend->right = lprefix; lprefix->left = matchend; }
        else matches = lprefix;
        matchend = prefixend;
    }
    if (lsubstr) {
        if (matches) { matchend->right = lsubstr; lsubstr->left = matchend; }
        else matches = lsubstr;
        matchend = substrend;
    }
    curr = sel = matches;
    calcoffsets();
}

/* =============================================================================
 *  文本编辑
 * ============================================================================= */
static void
insert(const char *str, ssize_t n)
{
    if (have_sel) {
        memmove(text + sel_start, text + sel_end, strlen(text) - sel_end + 1);
        cursor = sel_start;
        clear_sel();
    }
    if (strlen(text) + n > sizeof text - 1) return;
    memmove(&text[cursor + n], &text[cursor], sizeof text - cursor - MAX(n, 0));
    if (n > 0) memcpy(&text[cursor], str, n);
    cursor += n;
    match();
}

static size_t
nextrune(int inc)
{
    ssize_t n;
    for (n = cursor + inc; n + inc >= 0 && (text[n] & 0xc0) == 0x80; n += inc);
    return n;
}

static void
movewordedge(int dir)
{
    if (dir < 0) {
        while (cursor > 0 && strchr(worddelims, text[nextrune(-1)]))
            cursor = nextrune(-1);
        while (cursor > 0 && !strchr(worddelims, text[nextrune(-1)]))
            cursor = nextrune(-1);
    } else {
        while (text[cursor] && strchr(worddelims, text[cursor]))
            cursor = nextrune(+1);
        while (text[cursor] && !strchr(worddelims, text[cursor]))
            cursor = nextrune(+1);
    }
}

/* =============================================================================
 *  键盘处理
 * ============================================================================= */
static void
keypress(XKeyEvent *ev)
{
    char buf[64];
    int len;
    KeySym ksym = NoSymbol;
    Status status;
    len = XmbLookupString(xic, ev, buf, sizeof buf, &ksym, &status);

    int ctrl  = (ev->state & ControlMask) != 0;
    int shift = (ev->state & ShiftMask)   != 0;
    int alt   = (ev->state & Mod1Mask)    != 0;

    switch (status) {
    default: return;
    case XLookupChars: goto insert;
    case XLookupKeySym:
    case XLookupBoth: break;
    }

    if (ctrl && shift && !alt) {
        switch (ksym) {
        case XK_Left:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(-1); update_sel(); goto draw;
        case XK_Right:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(+1); update_sel(); goto draw;
        case XK_Home:
            if (!have_sel) sel_anchor = cursor;
            cursor = 0; update_sel(); goto draw;
        case XK_End:
            if (!have_sel) sel_anchor = cursor;
            cursor = strlen(text); update_sel(); goto draw;
        default: break;
        }
    }

    if (ctrl && !shift && !alt) {
        switch (ksym) {
        case XK_a: select_all_text(); goto draw;
        case XK_c: copy_selection(clip); goto draw;
        case XK_x: cut_selection(); goto draw;
        case XK_v: request_paste(clip); return;
        case XK_q: cleanup(1);
        case XK_Left:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(-1); update_sel(); goto draw;
        case XK_Right:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(+1); update_sel(); goto draw;
        case XK_Home:
            if (!have_sel) sel_anchor = cursor;
            cursor = 0; update_sel(); goto draw;
        case XK_End:
            if (!have_sel) sel_anchor = cursor;
            cursor = strlen(text); update_sel(); goto draw;
        case XK_BackSpace:
            if (have_sel) { delete_selection(); goto draw; }
            while (cursor > 0 && strchr(worddelims, text[nextrune(-1)]))
                insert(NULL, nextrune(-1) - cursor);
            while (cursor > 0 && !strchr(worddelims, text[nextrune(-1)]))
                insert(NULL, nextrune(-1) - cursor);
            goto draw;
        case XK_Delete: {
            if (have_sel) { delete_selection(); goto draw; }
            size_t start = cursor;
            while (text[cursor] && strchr(worddelims, text[cursor])) cursor = nextrune(+1);
            while (text[cursor] && !strchr(worddelims, text[cursor])) cursor = nextrune(+1);
            if (cursor > start) insert(NULL, (ssize_t)start - (ssize_t)cursor);
            goto draw;
        }
        default: return;
        }
    }

    if (alt && !ctrl) {
        switch (ksym) {
        case XK_b: case XK_Left:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(-1); update_sel(); goto draw;
        case XK_f: case XK_Right:
            if (!have_sel) sel_anchor = cursor;
            movewordedge(+1); update_sel(); goto draw;
        case XK_BackSpace:
            if (have_sel) { delete_selection(); goto draw; }
            while (cursor > 0 && strchr(worddelims, text[nextrune(-1)]))
                insert(NULL, nextrune(-1) - cursor);
            while (cursor > 0 && !strchr(worddelims, text[nextrune(-1)]))
                insert(NULL, nextrune(-1) - cursor);
            goto draw;
        default: return;
        }
    }

    if (shift && !ctrl && !alt) {
        switch (ksym) {
        case XK_Left:
            if (!have_sel) sel_anchor = cursor;
            if (cursor > 0) cursor = nextrune(-1);
            update_sel(); goto draw;
        case XK_Right:
            if (!have_sel) sel_anchor = cursor;
            if (text[cursor]) cursor = nextrune(+1);
            update_sel(); goto draw;
        case XK_Home:
            if (!have_sel) sel_anchor = cursor;
            cursor = 0; update_sel(); goto draw;
        case XK_End:
            if (!have_sel) sel_anchor = cursor;
            cursor = strlen(text); update_sel(); goto draw;
        case XK_Up:
            if (!have_sel) sel_anchor = cursor;
            cursor = 0; update_sel(); goto draw;
        case XK_Down:
            if (!have_sel) sel_anchor = cursor;
            cursor = strlen(text); update_sel(); goto draw;
        case XK_Delete: cut_selection(); goto draw;
        case XK_Insert: request_paste(clip); return;
        default: break;
        }
    }

    switch (ksym) {
    default:
    insert:
        if (!iscntrl((unsigned char)*buf)) insert(buf, len);
        break;
    case XK_Delete: case XK_KP_Delete:
        if (have_sel) { delete_selection(); break; }
        if (text[cursor] == '\0') return;
        cursor = nextrune(+1);
        __attribute__((fallthrough));
    case XK_BackSpace:
        if (have_sel) { delete_selection(); break; }
        if (cursor == 0) return;
        insert(NULL, nextrune(-1) - cursor);
        break;
    case XK_End: case XK_KP_End:
        if (have_sel) { cursor = sel_end; clear_sel(); break; }
        if (text[cursor] != '\0') { cursor = strlen(text); break; }
        if (next) {
            curr = matchend; calcoffsets();
            curr = prev; calcoffsets();
            while (next && (curr = curr->right)) calcoffsets();
        }
        sel = matchend; break;
    case XK_Escape: cleanup(1);
    case XK_Home: case XK_KP_Home:
        if (have_sel) { cursor = sel_start; clear_sel(); break; }
        if (sel == matches) { cursor = 0; clear_sel(); break; }
        sel = curr = matches; calcoffsets(); break;
    case XK_Left: case XK_KP_Left:
        if (have_sel) { cursor = sel_start; clear_sel(); break; }
        if (cursor > 0 && (!sel || !sel->left || effective_lines() > 0)) {
            cursor = nextrune(-1); break;
        }
        if (effective_lines() > 0) return;
        __attribute__((fallthrough));
    case XK_Up: case XK_KP_Up:
        if (sel && sel->left && (sel = sel->left)->right == curr) {
            curr = prev; calcoffsets();
        }
        break;
    case XK_Next: case XK_KP_Next:
        if (!next) return;
        sel = curr = next; calcoffsets(); break;
    case XK_Prior: case XK_KP_Prior:
        if (!prev) return;
        sel = curr = prev; calcoffsets(); break;
    case XK_Return: case XK_KP_Enter:
        if (sel && !(ev->state & ShiftMask)) {
            if (cfg.print_index) {
                int idx = 1;
                for (struct item *it = items; it && it->text; it++, idx++)
                    if (it == sel) { printf("%d\n", idx); break; }
            } else puts(sel->text);
        } else puts(text);
        if (!(ev->state & ControlMask)) cleanup(0);
        if (sel) sel->out = 1;
        break;
    case XK_Right: case XK_KP_Right:
        if (have_sel) { cursor = sel_end; clear_sel(); break; }
        if (text[cursor] != '\0') { cursor = nextrune(+1); break; }
        if (effective_lines() > 0) return;
        __attribute__((fallthrough));
    case XK_Down: case XK_KP_Down:
        if (sel && sel->right && (sel = sel->right) == next) {
            curr = next; calcoffsets();
        }
        break;
    case XK_Tab:
        if (!sel) return;
        cursor = strnlen(sel->text, sizeof text - 1);
        memcpy(text, sel->text, cursor);
        text[cursor] = '\0';
        clear_sel(); match();
        break;
    }
draw:
    drawmenu();
    /* 若动画运行，同步刷新最后一帧 */
    if (anim.active) {
        double t = (now_sec() - anim.start_sec) / anim.duration_sec;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        double op, sc, dx, dy;
        anim_get_state(t, &op, &sc, &dx, &dy);
        blit_animated(op, sc, dx, dy);
    }
}

static void
paste(void)
{
    char *p, *q;
    int di; unsigned long dl; Atom da;
    if (XGetWindowProperty(dpy, win, utf8, 0, (sizeof text / 4) + 1, False,
                           utf8, &da, &di, &dl, &dl, (unsigned char **)&p) == Success && p) {
        insert(p, (q = strchr(p, '\n')) ? q - p : (ssize_t)strlen(p));
        XFree(p);
    }
    clear_sel();
    drawmenu();
}

static void
readstdin(void)
{
    char *line = NULL;
    size_t i, itemsiz = 0, linesiz = 0;
    ssize_t len;
    for (i = 0; (len = getline(&line, &linesiz, stdin)) != -1; i++) {
        if (i + 1 >= itemsiz) {
            itemsiz += 256;
            items = realloc(items, itemsiz * sizeof(*items));
            if (!items) { fprintf(stderr, "realloc 失败\n"); exit(1); }
        }
        if (line[len - 1] == '\n') line[len - 1] = '\0';
        items[i].text = strdup(line);
        items[i].out = 0;
    }
    free(line);
    if (items) items[i].text = NULL;
}

/* =============================================================================
 *  字体、几何、热重载
 * ============================================================================= */
static void
reload_fonts(void)
{
    if (drw->fonts) { drw_fontset_free(drw->fonts); drw->fonts = NULL; }

    static char fbuf[512];
    const char *fonts[MAX_FONTS + 1];
    int nf = 0;

    if (cli_font) {
        snprintf(fbuf, sizeof fbuf, "%s", cli_font);
        fonts[nf++] = fbuf;
    } else {
        snprintf(fbuf, sizeof fbuf, "%s:size=%d",
                 cfg.font_family ? cfg.font_family : "sans-serif",
                 cfg.font_size > 0 ? cfg.font_size : 16);
        fonts[nf++] = fbuf;
        for (int i = 0; i < cfg.n_fallbacks && nf < MAX_FONTS; i++)
            fonts[nf++] = cfg.font_fallbacks[i];
    }

    if (!drw_fontset_create(drw, fonts, nf)) {
        fprintf(stderr, "致命错误：无可用字体\n");
        exit(1);
    }
    lrpad = drw->fonts->h;
    bh    = drw->fonts->h + 2;
}

static void
compute_geometry(int *out_x, int *out_y, unsigned int *out_w, unsigned int *out_h)
{
    int lines = effective_lines();
    if (lines < 0) lines = 0;
    unsigned int calc_h = (lines + 1) * (unsigned int)bh;
    unsigned int calc_w = 0;
    int x = 0, y = 0;

    if (parentwin == root) {
        int n;
        XineramaScreenInfo *info = XineramaQueryScreens(dpy, &n);
        if (info && n > 0) {
            int i = 0;
            if (mon >= 0 && mon < n) i = mon;
            else {
                Window w, dw, *dws; unsigned int du; int di;
                XGetInputFocus(dpy, &w, &di);
                int area = 0; Window pw; XWindowAttributes wa;
                if (w != root && w != PointerRoot && w != None) {
                    do {
                        if (XQueryTree(dpy, (pw = w), &dw, &w, &dws, &du) && dws)
                            XFree(dws);
                    } while (w != root && w != pw);
                    if (XGetWindowAttributes(dpy, pw, &wa))
                        for (int j = 0; j < n; j++) {
                            int a = INTERSECT(wa.x, wa.y, wa.width, wa.height, info[j]);
                            if (a > area) { area = a; i = j; }
                        }
                }
            }
            int scrw = info[i].width, scrh = info[i].height;
            int scrx = info[i].x_org,  scry = info[i].y_org;

            if (cfg.width_pct >= 0)      calc_w = scrw * cfg.width_pct / 100;
            else if (cfg.width > 0)      calc_w = cfg.width;
            else                         calc_w = scrw;

            if (cfg.height_pct >= 0)     calc_h = scrh * cfg.height_pct / 100;
            else if (cfg.height > 0)     calc_h = cfg.height;

            switch (cfg.anchor) {
            case ANCHOR_TOP_LEFT:
                x = scrx + cfg.margin_left;
                y = scry + cfg.margin_top; break;
            case ANCHOR_TOP:
                x = scrx + (scrw - (int)calc_w) / 2;
                y = scry + cfg.margin_top; break;
            case ANCHOR_TOP_RIGHT:
                x = scrx + scrw - calc_w - cfg.margin_right;
                y = scry + cfg.margin_top; break;
            case ANCHOR_RIGHT:
                x = scrx + scrw - calc_w - cfg.margin_right;
                y = scry + (scrh - (int)calc_h) / 2; break;
            case ANCHOR_CENTER:
                x = scrx + (scrw - (int)calc_w) / 2;
                y = scry + (scrh - (int)calc_h) / 2; break;
            case ANCHOR_BOTTOM_RIGHT:
                x = scrx + scrw - calc_w - cfg.margin_right;
                y = scry + scrh - calc_h - cfg.margin_bottom; break;
            case ANCHOR_BOTTOM:
                x = scrx + (scrw - (int)calc_w) / 2;
                y = scry + scrh - calc_h - cfg.margin_bottom; break;
            case ANCHOR_BOTTOM_LEFT:
                x = scrx + cfg.margin_left;
                y = scry + scrh - calc_h - cfg.margin_bottom; break;
            case ANCHOR_LEFT:
                x = scrx + cfg.margin_left;
                y = scry + (scrh - (int)calc_h) / 2; break;
            }
            XFree(info);
        } else {
            int scrw = DisplayWidth(dpy, screen);
            int scrh = DisplayHeight(dpy, screen);
            calc_w = (cfg.width_pct >= 0) ? (unsigned)(scrw * cfg.width_pct / 100)
                   : (cfg.width > 0)      ? (unsigned)cfg.width : (unsigned)scrw;
            if (cfg.height_pct >= 0)      calc_h = scrh * cfg.height_pct / 100;
            else if (cfg.height > 0)      calc_h = cfg.height;
            switch (cfg.anchor) {
            case ANCHOR_TOP_LEFT: case ANCHOR_TOP: case ANCHOR_TOP_RIGHT:
                y = cfg.margin_top; break;
            case ANCHOR_BOTTOM_LEFT: case ANCHOR_BOTTOM: case ANCHOR_BOTTOM_RIGHT:
                y = scrh - calc_h - cfg.margin_bottom; break;
            default: y = (scrh - (int)calc_h) / 2; break;
            }
            switch (cfg.anchor) {
            case ANCHOR_TOP_LEFT: case ANCHOR_BOTTOM_LEFT: case ANCHOR_LEFT:
                x = cfg.margin_left; break;
            case ANCHOR_TOP_RIGHT: case ANCHOR_BOTTOM_RIGHT: case ANCHOR_RIGHT:
                x = scrw - calc_w - cfg.margin_right; break;
            default: x = (scrw - (int)calc_w) / 2; break;
            }
        }
    } else {
        XWindowAttributes wa;
        if (XGetWindowAttributes(dpy, parentwin, &wa)) {
            calc_w = wa.width;
            calc_h = (lines + 1) * (unsigned int)bh;
            x = 0; y = 0;
        }
    }
    *out_x = x; *out_y = y; *out_w = calc_w; *out_h = calc_h;
}

static void
cli_replace_str(char **dst, const char *src)
{
    if (*dst) { free(*dst); *dst = NULL; }
    if (src) {
        *dst = strdup(src);
        if (!*dst) { perror("strdup"); exit(1); }
    }
}

static void
apply_cli_overrides(void)
{
    if (cli_bg) cli_replace_str(&cfg.col_bg, cli_bg);
    if (cli_fg) cli_replace_str(&cfg.col_fg, cli_fg);
    if (cli_sb) cli_replace_str(&cfg.col_selection_bg, cli_sb);
    if (cli_sf) cli_replace_str(&cfg.col_selection, cli_sf);
    if (cli_case_insensitive) { fstrncmp = strncasecmp; fstrstr = NULL; }
}

static void
reapply_config(void)
{
    if (config_reload_if_changed(&cfg) != 1) return;

    apply_cli_overrides();
    reload_fonts();
    build_schemes();

    const char *prompt = cli_prompt ? cli_prompt : cfg.prompt_text;
    promptw = (prompt && *prompt) ? TEXTW(prompt) - lrpad / 4 : 0;

    int x, y;
    unsigned int w, h;
    compute_geometry(&x, &y, &w, &h);
    mw = w; mh = h;
    inputw = mw / 3;

    if (win) {
        if (!embed) XMoveResizeWindow(dpy, win, x, y, mw, mh);
        else        XResizeWindow(dpy, win, mw, mh);
    }
    if (drw) drw_resize(drw, mw, mh);

    match();
    calcoffsets();
    drawmenu();
}

/* =============================================================================
 *  事件循环
 * ============================================================================= */
static void
run(void)
{
    XEvent ev;
    int xfd = ConnectionNumber(dpy);

    while (1) {
        while (XPending(dpy)) {
            XNextEvent(dpy, &ev);
            if (XFilterEvent(&ev, win)) continue;
            switch (ev.type) {
            case DestroyNotify:
                if (ev.xdestroywindow.window != win) break;
                cleanup(1);
            case Expose:
                if (ev.xexpose.count == 0) {
                    if (anim.active) {
                        double t = (now_sec() - anim.start_sec) / anim.duration_sec;
                        if (t < 0) t = 0;
                        if (t > 1) t = 1;
                        double op, sc, dx, dy;
                        anim_get_state(t, &op, &sc, &dx, &dy);
                        blit_animated(op, sc, dx, dy);
                    } else {
                        drw_map(drw, win, 0, 0, mw, mh);
                    }
                }
                break;
            case FocusIn:
                if (ev.xfocus.window != win) grabfocus();
                else { if (xic) XSetICFocus(xic); grabkeyboard(); }
                break;
            case FocusOut:
                if (xic) XUnsetICFocus(xic);
                break;
            case KeyPress: keypress(&ev.xkey); break;
            case SelectionNotify:
                if (ev.xselection.property == utf8) paste();
                break;
            case SelectionRequest: {
                XSelectionRequestEvent *req = &ev.xselectionrequest;
                XSelectionEvent sev;
                memset(&sev, 0, sizeof sev);
                sev.type = SelectionNotify;
                sev.display = req->display;
                sev.requestor = req->requestor;
                sev.selection = req->selection;
                sev.target = req->target;
                sev.property = req->property;
                sev.time = req->time;
                if (clipboard_data && req->property != None)
                    XChangeProperty(dpy, req->requestor, req->property, utf8, 8,
                                    PropModeReplace,
                                    (unsigned char *)clipboard_data,
                                    (int)clipboard_len);
                else sev.property = None;
                XSendEvent(dpy, req->requestor, False, 0, (XEvent *)&sev);
                break;
            }
            case VisibilityNotify:
                if (ev.xvisibility.state != VisibilityUnobscured)
                    XRaiseWindow(dpy, win);
                break;
            case ButtonPress: {
                XButtonEvent *bev = &ev.xbutton;
                if (bev->button == 4) {
                    if (sel && sel->left && (sel = sel->left)->right == curr) {
                        curr = prev; calcoffsets();
                    }
                    drawmenu();
                } else if (bev->button == 5) {
                    if (sel && sel->right && (sel = sel->right) == next) {
                        curr = next; calcoffsets();
                    }
                    drawmenu();
                } else if (bev->button == 1) {
                    if ((int)bev->y < bh) {
                        size_t pos = pixel_to_cursor(bev->x - text_x_origin);
                        if (bev->time - last_click_time < 400 &&
                            abs(bev->x - last_click_x) < 5) click_count++;
                        else click_count = 1;
                        last_click_time = bev->time;
                        last_click_x = bev->x;
                        if (click_count == 1) {
                            sel_anchor = pos; cursor = pos;
                            sel_start = sel_end = pos; have_sel = 0; selecting = 1;
                        } else if (click_count == 2) {
                            select_word_at(pos); selecting = 0;
                        } else {
                            select_all_text(); selecting = 0;
                        }
                        drawmenu();
                    } else if (sel) {
                        puts(sel->text);
                        cleanup(0);
                    }
                }
                break;
            }
            case ButtonRelease:
                if (ev.xbutton.button == 1) selecting = 0;
                break;
            case MotionNotify:
                if (selecting) {
                    size_t pos = pixel_to_cursor(ev.xmotion.x - text_x_origin);
                    cursor = pos; update_sel(); drawmenu();
                }
                break;
            }
        }

        int anim_us = anim_next_timeout_us();
        int timeout_us = 250000;   /* 250ms：配置文件热重载轮询 */
        if (anim.active && (anim_us < 0 || anim_us < timeout_us))
            timeout_us = anim_us;
        if (timeout_us < 0) timeout_us = 0;

        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(xfd, &fds);
        struct timeval tv = {
            .tv_sec  = timeout_us / 1000000,
            .tv_usec = timeout_us % 1000000,
        };
        int rv = select(xfd + 1, &fds, NULL, NULL, &tv);
        if (rv == 0) {
            if (anim.active) {
                anim_tick();
            } else {
                reapply_config();
            }
        }
    }
}

/* =============================================================================
 *  Setup
 * ============================================================================= */
static void
setup(void)
{
    XSetWindowAttributes swa;
    XIM xim;
    XClassHint ch = { "dmenu", "dmenu" };
    int x = 0, y = 0;

    build_schemes();
    clip       = XInternAtom(dpy, "CLIPBOARD", False);
    utf8       = XInternAtom(dpy, "UTF8_STRING", False);
    wm_opacity = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);

    const char *prompt = cli_prompt ? cli_prompt : cfg.prompt_text;
    promptw = (prompt && *prompt) ? TEXTW(prompt) - lrpad / 4 : 0;

    compute_geometry(&x, &y, &mw, &mh);
    inputw = mw / 3;
    match();
    input_scroll = 0;

    swa.override_redirect = True;
    swa.background_pixel  = scheme[SchemeNorm][ColBg].pixel;
    swa.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
                     VisibilityChangeMask | ButtonPressMask | ButtonReleaseMask |
                     ButtonMotionMask | FocusChangeMask;
    win = XCreateWindow(dpy, root, x, y, mw, mh, 0,
                        CopyFromParent, CopyFromParent, CopyFromParent,
                        CWOverrideRedirect | CWBackPixel | CWEventMask, &swa);
    XSetClassHint(dpy, win, &ch);

    /* 检测 XRender（缩放动画用） */
    xrender_ok = XRenderQueryExtension(dpy, &xrender_event_base, &xrender_error_base);
    if (xrender_ok) {
        xr_format = XRenderFindVisualFormat(dpy, DefaultVisual(dpy, screen));
        if (!xr_format) xrender_ok = 0;
    }

    if ((xim = XOpenIM(dpy, NULL, NULL, NULL)) == NULL)
        fprintf(stderr, "XOpenIM 失败\n");
    xic = XCreateIC(xim,
                    XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                    XNClientWindow, win, XNFocusWindow, win, NULL);
    if (!xic) fprintf(stderr, "XCreateIC 失败\n");

    XMapRaised(dpy, win);
    if (xic) XSetICFocus(xic);

    if (embed) {
        XReparentWindow(dpy, win, parentwin, x, y);
        XSelectInput(dpy, parentwin, FocusChangeMask | SubstructureNotifyMask);
        Window dw, w, *dws; unsigned int du;
        if (XQueryTree(dpy, parentwin, &dw, &w, &dws, &du) && dws) {
            for (unsigned i = 0; i < du && dws[i] != win; ++i)
                XSelectInput(dpy, dws[i], FocusChangeMask);
            XFree(dws);
        }
        grabfocus();
    }

    drw_resize(drw, mw, mh);
    drawmenu();

    /* 启动进入动画（非阻塞，事件循环推进） */
    if (cfg.animation) anim_start(0);
    else               blit_animated(1.0, 1.0, 0.0, 0.0);
}

/* =============================================================================
 *  杂项
 * ============================================================================= */
static char *
cistrstr(const char *h, const char *n)
{
    size_t i;
    if (!n[0]) return (char *)h;
    for (; *h; ++h) {
        for (i = 0; n[i] &&
             tolower((unsigned char)n[i]) == tolower((unsigned char)h[i]); ++i);
        if (n[i] == '\0') return (char *)h;
    }
    return NULL;
}

static void
usage(void)
{
    fprintf(stderr,
        "用法: dmenu [选项]\n"
        "配置文件: ~/.config/dmenu/config.lua (热重载)\n\n"
        "  -b            底部显示（覆盖 anchor）\n"
        "  -c            窗口居中\n"
        "  -f            快速模式（读取 stdin 前先抓键盘）\n"
        "  -i            大小写不敏感匹配\n"
        "  -l <行数>     纵向列表行数\n"
        "  -m <显示器>   显示器索引\n"
        "  -p <提示>     提示文本\n"
        "  -fn <字体>    字体（如 'monospace:size=12'）\n"
        "  -nb/-nf       普通背景/前景色\n"
        "  -sb/-sf       选中背景/前景色\n"
        "  -w <窗口>     嵌入到指定窗口\n"
        "  -v            版本\n");
    exit(0);
}

/* =============================================================================
 *  main
 * ============================================================================= */
int
main(int argc, char *argv[])
{
    config_defaults(&cfg);

    char cfgpath[512] = {0};
    const char *home = getenv("HOME");
    const char *xdg  = getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) snprintf(cfgpath, sizeof cfgpath, "%s/dmenu/config.lua", xdg);
    else if (home && *home)
        snprintf(cfgpath, sizeof cfgpath, "%s/.config/dmenu/config.lua", home);
    cfg.path = strdup(cfgpath);

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) { puts("dmenux-6.2"); return 0; }
    }

    struct stat st;
    if (stat(cfgpath, &st) == 0) {
        cfg.mtime = st.st_mtime;
        config_load(&cfg, cfgpath);
        if (cfg.mtime == 0) cfg.mtime = st.st_mtime;
    }

    int fast = 0;
    for (int i = 1; i < argc; i++) {
        if      (!strcmp(argv[i], "-b"))  cli_topbar = 0;
        else if (!strcmp(argv[i], "-c"))  cli_centered = 1;
        else if (!strcmp(argv[i], "-f"))  fast = 1;
        else if (!strcmp(argv[i], "-i"))  cli_case_insensitive = 1;
        else if (i + 1 == argc) usage();
        else if (!strcmp(argv[i], "-l"))  cli_lines  = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-m"))  mon        = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-p"))  cli_prompt = argv[++i];
        else if (!strcmp(argv[i], "-fn")) cli_font   = argv[++i];
        else if (!strcmp(argv[i], "-nb")) cli_bg     = argv[++i];
        else if (!strcmp(argv[i], "-nf")) cli_fg     = argv[++i];
        else if (!strcmp(argv[i], "-sb")) cli_sb     = argv[++i];
        else if (!strcmp(argv[i], "-sf")) cli_sf     = argv[++i];
        else if (!strcmp(argv[i], "-w"))  embed      = argv[++i];
        else usage();
    }

    if (cli_case_insensitive) { fstrncmp = strncasecmp; fstrstr = cistrstr; }
    apply_cli_overrides();

    if (!cfg.multi_instance) {
        int r = acquire_singleton_lock();
        if (r == 1) {
            fputs("dmenu: 已有实例在运行，退出。\n", stderr);
            return 0;
        }
    }

    if (!setlocale(LC_CTYPE, "") || !XSupportsLocale())
        fputs("警告: 无 locale 支持\n", stderr);
    if (!(dpy = XOpenDisplay(NULL))) {
        fprintf(stderr, "无法打开显示\n");
        return 1;
    }
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);
    if (!embed || !(parentwin = strtol(embed, NULL, 0)))
        parentwin = root;

    XWindowAttributes wa;
    if (!XGetWindowAttributes(dpy, parentwin, &wa)) {
        parentwin = root;
        XGetWindowAttributes(dpy, parentwin, &wa);
    }

    drw = drw_create(dpy, screen, root, wa.width, wa.height);
    reload_fonts();

    if (fast && !isatty(0)) {
        grabkeyboard();
        readstdin();
    } else {
        readstdin();
        grabkeyboard();
    }

    setup();
    run();
    cleanup(0);
}
```

---

## `config.lua`（完整 DSL 示例）

```lua
-- ~/.config/dmenu/config.lua
-- ============================================================================
--  每个字段均可省略；省略时保留内置默认值。
--  命令行参数优先于本文件（-nb / -nf / -sb / -sf / -fn / -l / -p / -b / -c / -i）。
--  保存本文件即可热重载，无需重启。
-- ============================================================================

return {

    behavior = {
        multi_instance     = false,
        print_index        = false,
        matching_algorithm = "normal",  -- "normal" | "prefix" | "fuzzy"
    },

    font = {
        family    = "FiraCode Nerd Font",
        size      = 16,
        fallbacks = { "Noto Sans", "WenQuanYi Micro Hei", "sans-serif" },
    },

    window = {
        width     = 800,            -- 数字 = 像素；"60%" = 屏幕百分比
        height    = 400,            -- 数字 = 像素；"40%" = 屏幕百分比
        min_width = 500,
        anchor    = "center",       -- top-left|top|top-right
                                    -- right|center|left
                                    -- bottom-left|bottom|bottom-right
        margin    = { top = 0, bottom = 0, left = 0, right = 0 },
    },

    layout = {
        padding        = { top = 8, bottom = 8, left = 8, right = 8 },
        border_width   = 0,
        outline_width  = 0,
        corner_radius  = 0,
        result_spacing = 0,
        num_results    = 5,
    },

    theme = "nord",  -- dracula | gruvbox | nord | solarized | tokyonight

    prompt = {
        text        = "❯ ",
        placeholder = "Type to search…",
    },

    cursor = {
        style     = "bar",       -- "bar" | "block" | "underscore"
        thickness = 2,
        color     = "#ffc60d",
    },

    -- ========================================================================
    --  animation —— Material Design 3 风格 + 方向性滑入 / 滑出
    -- ========================================================================
    animation = {
        enabled = true,

        -- 时长（毫秒）
        enter_ms = 300,          -- Material 3 推荐：300ms
        exit_ms  = 200,          -- Material 3 推荐：200ms

        -- 进入 / 退出方向：
        --   "auto"          根据 window.anchor 自动推导（默认）
        --   "center"        无位移，只做淡入 + 缩放
        --   "top"           从屏幕上方滑入（从上向中间移动）
        --   "bottom"        从屏幕下方滑入（从下向中间移动）
        --   "left"          从屏幕左侧滑入（从左向中间移动）
        --   "right"         从屏幕右侧滑入（从右向中间移动）
        --   "top-left"      对角线：从左上滑入
        --   "top-right"     对角线：从右上滑入
        --   "bottom-left"   对角线：从左下滑入
        --   "bottom-right"  对角线：从右下滑入
        enter_from = "auto",
        exit_to    = "auto",     -- "auto" = 与 enter_from 同向

        -- 位移距离（像素）。对角线会按 1/√2 分量分配。
        enter_distance = 40,
        exit_distance  = 40,

        -- 缩放（1.0 = 不缩放）
        enter_scale = 0.92,
        exit_scale  = 0.92,

        -- 最小不透明度（0.0 = 完全透明）
        opacity_min = 0.0,

        -- 退出前保持终帧的时长（毫秒）
        hold_ms = 40,

        -- 缓动曲线：
        --   "standard"              | 通用
        --   "emphasized-decelerate" | 强调减速（推荐进入）
        --   "emphasized-accelerate" | 强调加速（推荐退出）
        --   "decelerate"            | 减速
        --   "accelerate"            | 加速
        --   "linear"                | 线性
        enter_easing = "emphasized-decelerate",
        exit_easing  = "emphasized-accelerate",
    },
}
```

---

## 使用示例

### 从左侧滑入到中央
```lua
window    = { anchor = "center" },
animation = {
    enabled       = true,
    enter_from    = "left",
    exit_to       = "right",
    enter_distance = 200,
    exit_distance  = 200,
    enter_scale   = 1.0,
    exit_scale    = 1.0,
}
```

### 从顶部滑入到中央
```lua
window    = { anchor = "center" },
animation = {
    enabled       = true,
    enter_from    = "top",
    exit_to       = "bottom",
    enter_distance = 120,
    exit_distance  = 120,
    enter_scale   = 1.0,
    exit_scale    = 1.0,
}
```

### 对角线：从左上滑入
```lua
animation = {
    enabled        = true,
    enter_from     = "top-left",
    exit_to        = "bottom-right",
    enter_distance = 80,
    exit_distance  = 80,
    enter_scale    = 1.0,
    exit_scale     = 1.0,
}
```

### 纯淡入淡出
```lua
animation = {
    enabled       = true,
    enter_from    = "center",
    exit_to       = "center",
    enter_scale   = 1.0,
    exit_scale    = 1.0,
    opacity_min   = 0.0,
}
```

---

## Makefile

```make
CFLAGS = -O2 -Wall -Wextra -D_GNU_SOURCE \
         -I/usr/include/freetype2 -I/usr/include/libpng16 \
         -I/usr/include/lua5.4
LIBS   = -lX11 -lXft -lXinerama -lXrender -llua5.4 -lm

dmenu: main.c config.h
	cc $(CFLAGS) -o $@ main.c $(LIBS)
```

---

## 关键点回顾

1. **完整遵循 DSL 规范**：`config.h` 里的 `Config` 结构体字段、默认值、Lua 解析逻辑完全对应上一轮确认的 DSL 规范。
2. **方向性动画**：`Direction` 枚举 + `direction_to_sign()` 提供 10 种方向；`enter_from = "left"` 就是从左侧滑入到最终位置，`exit_to = "right"` 就是向右滑出。
3. **对角线单位化**：`top-left` 等对角线使用 `1/√2` 分量，保证总位移等于 `enter_distance`。
4. **XRender 优先，降级安全**：有 XRender 时使用变换矩阵实现缩放 + 位移；无 XRender 时退化为纯位移 + 淡入淡出。
5. **非阻塞进入 + 阻塞退出**：进入动画由事件循环推动（60fps 上限），退出动画在 `cleanup()` 中同步完成。
6. **热重载全字段生效**：字体、色板、几何、动画、光标、提示全都会在 mtime 变化后立即重新应用。