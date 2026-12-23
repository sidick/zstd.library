# Corrects a header made by sfdc:  cmake -DINPUT=... -DOUTPUT=... -P correct_header.cmake
file(READ ${INPUT} text)

string(REPLACE "**       All Rights Reserved\n" "**   BSD 2-Clause License: see LICENSE\n" text "${text}")
if(text MATCHES "Amiga, Inc|All Rights Reserved")
    message(FATAL_ERROR "${INPUT} has a copyright notice that is not ours")
endif()

# A 64-bit result needs a macro of its own: see zstd_amiga.h.
string(REGEX REPLACE "LP2\\((0x[0-9a-f]*, unsigned long long,)" "ZSTD_LP2_64(\\1" text "${text}")
if(text MATCHES "\n *LP[0-9A-Z]*\\(0x[0-9a-f]*, *(unsigned )?long long,")
    message(FATAL_ERROR "${INPUT} has a 64-bit result without a macro of its own")
endif()
file(WRITE ${OUTPUT} "${text}")
