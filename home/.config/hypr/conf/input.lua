-- Keyboard, mouse, touchpad, gestures, lid.

hl.config({
    input = {
        kb_layout          = "de",
        kb_variant         = "qwerty",
        numlock_by_default = true,
        follow_mouse       = 1,
        mouse_refocus      = false,
        accel_profile      = "flat",
        touchpad = {
            natural_scroll = false,
        },
    },
})

-- Touchpad: three fingers sideways changes workspace; pinch in tiles the window, pinch out floats it.
hl.gesture({ fingers = 3, direction = "horizontal", action = "workspace" })
hl.gesture({ fingers = 3, direction = "pinchin",    action = "float", mode = "tile" })
hl.gesture({ fingers = 3, direction = "pinchout",   action = "float", mode = "float" })

-- Closing the lid locks the session; it does not suspend (see the lid inhibitor in autostart.lua).
hl.bind("switch:on:Lid Switch", hl.dsp.exec_cmd("loginctl lock-session"), { locked = true, description = "Lid closed: lock" })
