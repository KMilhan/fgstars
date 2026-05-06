# SPDX-License-Identifier: BSD-3-Clause

if(TARGET GSL::gsl)
    set(GSL_FOUND TRUE)
    if(NOT GSL_VERSION)
        set(GSL_VERSION "2.8")
    endif()
    return()
endif()

include("${CMAKE_ROOT}/Modules/FindGSL.cmake")
