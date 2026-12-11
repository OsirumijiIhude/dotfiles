-- Two Dell E2220H side by side on top, the laptop panel centred below them.
-- The Dells are matched by description, so it does not matter which port each is on.

hl.monitor({ output = "desc:Dell Inc. DELL E2220H GF7V813", mode = "1920x1080@60", position = "0x0",      scale = 1 })
hl.monitor({ output = "desc:Dell Inc. DELL E2220H DF7V813", mode = "1920x1080@60", position = "1920x0",   scale = 1 })
hl.monitor({ output = "eDP-1",                              mode = "1920x1080@60", position = "960x1080", scale = 1 })

-- Any other screen: its preferred mode, placed automatically.
hl.monitor({ output = "", mode = "preferred", position = "auto", scale = 1 })
