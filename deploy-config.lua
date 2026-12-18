-- ~/.config/dmenu/config.lua
return {
    -- ============================================================
    -- Theme presets (all defined in this file — nothing hard-coded in C)
    -- Pick one with `theme = "<name>"` below.
    -- Any fields you set in `colors.*` override the theme.
    -- ============================================================
    themes = {
        dracula = {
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
            alternate_result_background = "#00000000",
            border                      = "#bd93f9",
            outline                     = "#080800",
            out                         = "#50fa7b",
        },
        gruvbox = {
            background                  = "#282828",
            foreground                  = "#ebdbb2",
            input                       = "#ebdbb2",
            input_background            = "#00000000",
            prompt                      = "#fabd2f",
            prompt_background           = "#00000000",
            placeholder                 = "#928374",
            selection                   = "#ebdbb2",
            selection_background        = "#98971a",
            alternate_result            = "#d5c4a1",
            alternate_result_background = "#00000000",
            border                      = "#98971a",
            outline                     = "#3c3836",
            out                         = "#8ec07c",
        },
        nord = {
            background                  = "#2e3440",
            foreground                  = "#d8dee9",
            input                       = "#d8dee9",
            input_background            = "#00000000",
            prompt                      = "#81a1c1",
            prompt_background           = "#00000000",
            placeholder                 = "#4c566a",
            selection                   = "#2e3440",
            selection_background        = "#88c0d0",
            alternate_result            = "#e5e9f0",
            alternate_result_background = "#00000000",
            border                      = "#88c0d0",
            outline                     = "#3b4252",
            out                         = "#a3be8c",
        },
        solarized = {
            background                  = "#002b36",
            foreground                  = "#839496",
            input                       = "#839496",
            input_background            = "#00000000",
            prompt                      = "#b58900",
            prompt_background           = "#00000000",
            placeholder                 = "#586e75",
            selection                   = "#002b36",
            selection_background        = "#839496",
            alternate_result            = "#93a1a1",
            alternate_result_background = "#00000000",
            border                      = "#268bd2",
            outline                     = "#073642",
            out                         = "#859900",
        },
        tokyonight = {
            background                  = "#1a1b26",
            foreground                  = "#c0caf5",
            input                       = "#c0caf5",
            input_background            = "#00000000",
            prompt                      = "#bb9af7",
            prompt_background           = "#00000000",
            placeholder                 = "#565f89",
            selection                   = "#1a1b26",
            selection_background        = "#7aa2f7",
            alternate_result            = "#9aa5ce",
            alternate_result_background = "#00000000",
            border                      = "#7aa2f7",
            outline                     = "#1f2335",
            out                         = "#9ece6a",
        },
    	gruber_darker_tsoding = {
            background                  = "#181818",
            foreground                  = "#e4e4ef",

            input                       = "#e4e4ef",
            input_background            = "#00000000",

            prompt                      = "#c9ab25",
            prompt_background           = "#00000000",

            placeholder                 = "#818181",

            selection                   = "#181818",
            selection_background        = "#c9ab25",

            alternate_result            = "#96a6c8",
            alternate_result_background = "#282828",

            border                      = "#c9ab25",
            outline                     = "#282828",

            out                         = "#73c936",
        },
    },

    -- Pick one of the themes above
    theme = "gruber_darker_tsoding",

    -- ============================================================
    -- Behavior / Font / Window / Layout / Prompt / Cursor — unchanged
    -- ============================================================
    behavior = {
        multi_instance     = false,
        print_index        = false,
        matching_algorithm = "fuzzy",
    },

    font = {
        family = "JetBrainsMono Nerd Font",
        size   = 15,
        fallbacks = { "Noto Color Emoji", "Symbols Nerd Font" },
    },

    window = {
        width     = "50%",
        height    = 0,
        min_width = 480,
        anchor    = "center",
        margin    = { top = 80, bottom = 80, left = 0, right = 0 },
    },

    layout = {
        padding        = { top = 12, bottom = 12, left = 14, right = 14 },
        border_width   = 2,
        outline_width  = 1,
        corner_radius  = 10,
        result_spacing = 4,
        num_results    = 6,
    },

    -- ============================================================
    -- Colors — OVERRIDES the theme above on a per-field basis
    -- (Anything you leave unset keeps the theme's value.)
    -- ============================================================
    colors = {
        alternate_result_background = "#1e1f29",
    },

    prompt = {
        text        = "❯ ",
        placeholder = "Type to search…",
    },

    cursor = {
        style     = "bar",
        thickness = 2,
        color     = "#f8f8f2",
    },

    pet = {
        enabled  = true,
        asset    = "/home/bakeman/code/dmenuxlua/assets/ghost-pet",
        side     = "left",
        gap      = 0,
        scale    = 10,
        float    = 10,   -- was "bob" — vertical wobble amplitude in pixels
        frame_ms = 300,
        body     = "#0ac1d5",
        outline  = "#273790",
        accent   = "#bd93f9",
    },

    animation = {
        enabled        = true,
        enter_ms       = 280,
        exit_ms        = 180,
        enter_from     = "auto",
        exit_to        = "auto",
        enter_distance = 40,
        exit_distance  = 40,
        enter_scale    = 0.92,
        exit_scale     = 0.92,
        opacity_min    = 0.0,
        hold_ms        = 40,
        enter_easing   = "emphasized-decelerate",
        exit_easing    = "emphasized-accelerate",
    },
}
