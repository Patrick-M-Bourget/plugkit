# Keep host identity stable across releases.
plugkit_add_effect(@NAME@
    PRODUCT_NAME "@PRODUCT@"
    COMPANY_NAME "@COMPANY@"
    BUNDLE_ID "@BUNDLE_ID@"
    PLUGIN_MANUFACTURER_CODE @MANUFACTURER_CODE@
    PLUGIN_CODE @PLUGIN_CODE@
    UI_MODULE core
    LTO "${@PREFIX@LTO}"
    STRIP "${@PREFIX@STRIP}")
