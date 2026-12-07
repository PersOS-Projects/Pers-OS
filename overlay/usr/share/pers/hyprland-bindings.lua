-- Physical key positions keep shortcuts usable with English and Persian layouts.
-- Remove symbolic and prior physical bindings before registering replacements.
for _, key in ipairs({
    "SUPER + Q", "SUPER + E", "SUPER + Return",
    "SUPER + code:24", "SUPER + code:26", "SUPER + code:36"
}) do
    hl.unbind(key)
end
hl.bind("SUPER + code:24", hl.dsp.exec_cmd("/usr/local/bin/pers-kitty"))
hl.bind("SUPER + code:26", hl.dsp.exec_cmd("dolphin"))
hl.bind("SUPER + code:36", hl.dsp.exec_cmd("/usr/local/bin/pers-kitty"))
