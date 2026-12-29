# EREs shared by the product design check and the Gallery's painter audit.
raw_colour='(^|[^A-Za-z0-9_])Colour *[({] *[0-9.]|Colour::(from[A-Za-z]+|greyLevel) *\(|Colours::|(^|[^A-Za-z0-9_])Colour[^;]*[({=] *0[xX][0-9A-Fa-f]{6}'

# A raw theme default used directly as paint will not follow the selected theme.
# Permit semantic colours, including disabled, metering and per-band colours.
fixed_decoration='\.(setColour|fillAll)[[:blank:]]*\([[:blank:]]*([a-zA-Z0-9_]+::)*colours?::(curveMain(Halo)?|structure(Lit|Line)?|refinedRing|refinedFace(Top|Mid|Edge)|hoverCardLine)([^a-zA-Z0-9_]|$)'
# Only explicit local style constants. Geometry, animation progress and semantic
# signal opacity are unrelated to the shared hover and readout styling.
local_style='(^|[^a-zA-Z0-9_])(const|constexpr)[[:blank:]]+(auto|float|double|int)[[:blank:]]+(hoverGlow(Alpha)?|hoverBrightness|readout(Font|Text)(Size|Height)|readout(Value|Label)Size)[[:blank:]]*[={][[:blank:]]*[0-9.]'
