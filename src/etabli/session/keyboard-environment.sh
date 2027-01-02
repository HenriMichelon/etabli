# GNU LGPL v3 with AI Restrictions
# Copyright (c) 2026-present, Henri Michelon
#
# This software is licensed under the GNU Lesser General Public
# License version 3 (LGPL v3), with additional restrictions
# prohibiting its use for training or improving artificial
# intelligence and machine learning systems.
#
# Commercial use, modification, and redistribution are permitted,
# subject to the terms and conditions of the license.
#
# This software is provided "AS IS", without warranty of any kind.
#
# See the LICENSE file at the root of this repository for
# the complete license terms and conditions.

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
