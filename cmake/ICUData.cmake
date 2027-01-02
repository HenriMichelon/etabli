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

if(POINTER_SIZE EQUAL 4)
    set(ICU_PREAMBLE ".386\n.model flat\n")
else()
    set(ICU_PREAMBLE "")
endif()
file(WRITE "${OUTPUT}" "${ICU_PREAMBLE}.const\nALIGN 16\nPUBLIC ${SYMBOL}\n${SYMBOL} LABEL BYTE\n")
file(SIZE "${INPUT}" ICU_DATA_SIZE)
set(ICU_OFFSET 0)
string(REPEAT "0[0-9a-f][0-9a-f]h," 32 ICU_ROW_PATTERN)
while(ICU_OFFSET LESS ICU_DATA_SIZE)
    file(READ "${INPUT}" ICU_DATA OFFSET ${ICU_OFFSET} LIMIT 4096 HEX)
    string(REGEX REPLACE "(..)" "0\\1h," ICU_DATA "${ICU_DATA}")
    string(REGEX REPLACE "(${ICU_ROW_PATTERN})" "\\1\nDB " ICU_DATA "${ICU_DATA}")
    string(REGEX REPLACE "DB $" "" ICU_DATA "${ICU_DATA}")
    string(REGEX REPLACE ",\n" "\n" ICU_DATA "${ICU_DATA}")
    string(REGEX REPLACE ",$" "" ICU_DATA "${ICU_DATA}")
    file(APPEND "${OUTPUT}" "DB ${ICU_DATA}\n")
    math(EXPR ICU_OFFSET "${ICU_OFFSET} + 4096")
endwhile()
file(APPEND "${OUTPUT}" "END\n")
