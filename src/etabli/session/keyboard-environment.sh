if [ -r /etc/default/keyboard ]; then
    . /etc/default/keyboard

    if [ "${XKBMODEL+x}" ]; then
        export XKB_DEFAULT_MODEL="${XKB_DEFAULT_MODEL-$XKBMODEL}"
    fi
    if [ "${XKBLAYOUT+x}" ]; then
        export XKB_DEFAULT_LAYOUT="${XKB_DEFAULT_LAYOUT-$XKBLAYOUT}"
    fi
    if [ "${XKBVARIANT+x}" ]; then
        export XKB_DEFAULT_VARIANT="${XKB_DEFAULT_VARIANT-$XKBVARIANT}"
    fi
    if [ "${XKBOPTIONS+x}" ]; then
        export XKB_DEFAULT_OPTIONS="${XKB_DEFAULT_OPTIONS-$XKBOPTIONS}"
    fi
fi
