-- ~/.config/dmenu/config.lua
-- All fields are optional; unset fields fall back to defaults in config.h.
-- The file MUST return a single table.

return {
    -- ============================================================
    -- Theme preset (dracula | gruvbox | nord | solarized | tokyonight)
    -- Applied first; individual `colors.*` below override it.
    -- ============================================================
    theme = "dracula",

    -- ============================================================
    -- Behavior
    -- ============================================================
    behavior = {
        multi_instance     = false,
        print_index        = false,
        matching_algorithm = "fuzzy",   -- "normal" | "prefix" | "fuzzy"
    },

    -- ============================================================
    -- Font
    -- ============================================================
    font = {
        family = "JetBrainsMono Nerd Font",
        size   = 15,
        fallbacks = {
            "Noto Color Emoji",
            "Symbols Nerd Font",
        },
    },

    -- ============================================================
    -- Window geometry
    -- width/height can be a number (px) or a string with '%'.
    -- margin can be a number or a {top,bottom,left,right} table.
    -- ============================================================
    window = {
        width     = "50%",
        height    = 0,        -- 0 = auto
        min_width = 480,
        anchor    = "center", -- top-left|top|top-right|right|center|
        -- bottom-right|bottom|bottom-left|left
        margin    = { top = 80, bottom = 80, left = 0, right = 0 },
    },

    -- ============================================================
    -- Layout
    -- ============================================================
    layout = {
        padding = { top = 12, bottom = 12, left = 14, right = 14 },
        border_width   = 2,
        outline_width  = 1,
        corner_radius  = 10,
        result_spacing = 4,
        num_results    = 6,
    },

    -- ============================================================
    -- Colors  (overrides theme preset)
    -- ============================================================
    colors = {
        background                  = "#282a36",
        foreground                  = "#f8f8f2",

            input                       = "#f8f8f2",
            input_background            = "#00000000",

            prompt                      = "#bd93f9",
            prompt_background           = "#00000000",

            placeholder                 = "#6272a4",

            selection                   = "#ffffff",
            selection_background        = "#bd93f9",

            alternate_result            = "#c0caf5",
            alternate_result_background = "#1e1f29",

            border                      = "#bd93f9",
            outline                     = "#080800",

            out                         = "#50fa7b",
    },

    -- ============================================================
    -- Prompt
    -- ============================================================
    prompt = {
        text        = "❯ ",
        placeholder = "Type to search…",
    },

    -- ============================================================
    -- Cursor
    -- ============================================================
    cursor = {
        style     = "bar",       -- "bar" | "block" | "underscore"
        thickness = 2,
        color     = "#f8f8f2",
    },

    -- ============================================================
    -- Built-in ghost pet
    -- Pre-drawn XPM frames are loaded into a small override-redirect window
    -- that snaps to the side of the dmenu window and follows it when moved.
    -- asset: a single .xpm file or a directory of 0.xpm, 1.xpm, ... frames.
    -- side: left | right | top | bottom; gap: pixels between windows.
    -- frame_ms: animation frame interval.
    -- ============================================================
    pet = {
        enabled  = true,
        --asset    = "assets/ghost-pet",
	asset    = "/home/bakeman/code/dmenuxlua/assets/ghost-pet",
        side     = "left",
        gap      = 0,
        scale    = 10,          -- nearest-neighbor scaling
        bob      = 10,          -- vertical float amplitude in pixels (0 = off)
        frame_ms = 300,
        -- XPM color keys: w = body, # = outline, p = accent
        body     = "#0ac1d5",
        outline  = "#273790",
        accent   = "#bd93f9",
    },

    -- ============================================================
    -- Animation  (Material Design 3 style)
    -- enter_from / exit_to: auto|center|top|bottom|left|right|
    --                        top-left|top-right|bottom-left|bottom-right
    -- easings: standard | emphasized-decelerate | emphasized-accelerate |
    --          decelerate | accelerate | linear
    -- ============================================================
    animation = {
        enabled        = true,
        enter_ms       = 280,
        exit_ms        = 180,

        enter_from     = "auto",       -- derived from window.anchor
        exit_to        = "auto",

        enter_distance = 40,
        exit_distance  = 40,

        enter_scale    = 0.92,         -- 1.0 = no scale
        exit_scale     = 0.92,

        opacity_min    = 0.0,          -- minimum opacity during animation
        hold_ms        = 40,           -- pause on end frame before exit

        enter_easing   = "emphasized-decelerate",
        exit_easing    = "emphasized-accelerate",
    },
}
