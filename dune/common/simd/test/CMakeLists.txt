# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

# We need to explicitly instantiate the tests for small groups of types --
# else the compiler will eat excessive amounts of memory.  This way it seems
# to stay below 1GByte (with g++ 4.9.2 -O0 -g on x86_64 GNU/Linux, looking at
# standardtest).
include(DuneInstance)

# Link all test targets in this directory against Dune::Common
link_libraries(Dune::Common)

# Additional SIMD test variants: Vc with 3 lanes (not a power of two). They
# exercise another code path but not the lane proxy operators, so they are
# only built on request, e.g. in a nightly job.
option(DUNE_SIMD_EXTENDED_TESTS "Build additional SIMD test variants (Vc with 3 lanes)" OFF)

# Syntax-only check of the lane proxy operators (dune-common#439). Overload
# resolution errors such as vector == proxy with Clang 15-17 show up already
# in -fsyntax-only, which generates no code and runs nothing, so it is much
# cheaper than building and running the tests. The quick checks cover the four
# proxy test points, Vc with 4 lanes and std::simd with the native ABI, for two
# element types each (fixed3 is excluded). The loop backend tests are checked
# for two element types. Each check is built with the flags of its test and
# labelled quick, so the quick CI job runs it. The full tests stay unlabelled
# and run in the expensive job with all types and variants.
#
# TYPES and POINTS are regular expressions on the source names.
set(SYNTAX_PROXY_POINTS "(BinaryOpsVectorProxy|BinaryOpsMixedVectorProxy|BinaryOpsProxyVector|BinaryOpsMixedProxyVector)_")

function(dune_add_syntax_check)
  cmake_parse_arguments(arg "VC;STDSIMD" "NAME;TYPES;POINTS" "SOURCES" ${ARGN})
  list(FILTER arg_SOURCES INCLUDE REGEX "${arg_TYPES}")
  if(arg_POINTS)
    list(FILTER arg_SOURCES INCLUDE REGEX "${arg_POINTS}")
  endif()
  list(FILTER arg_SOURCES EXCLUDE REGEX [[fixed3\.cc$|_3\.cc$]])
  add_library(${arg_NAME} OBJECT EXCLUDE_FROM_ALL ${arg_SOURCES})
  if(arg_VC)
    add_dune_vc_flags(${arg_NAME})
  endif()
  target_compile_options(${arg_NAME} PRIVATE -fsyntax-only)
  add_test(NAME ${arg_NAME}
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}
            --target ${arg_NAME} --config $<CONFIG> --parallel 4)
  set_tests_properties(${arg_NAME} PROPERTIES LABELS quick)
endfunction()

set(TYPES
  char "unsigned char" "signed char"
  short int long "long long"
  "unsigned short" unsigned "unsigned long" "unsigned long long"
  bool
  float double "long double"
  std::complex<float> std::complex<double> "std::complex<long double>"
  )

# Generate files with instantiations, external declarations, and also the
# invocations in the test for each instance.
dune_instance_begin(FILES looptest.hh looptest.cc)
foreach(SCALAR IN LISTS TYPES)
  dune_instance_add(ID "${SCALAR}")
  foreach(POINT IN ITEMS
      Type
      BinaryOpsScalarVector BinaryOpsVectorScalar)
    dune_instance_add(TEMPLATE POINT ID "${POINT}_${SCALAR}"
      FILES looptest_vector.cc)
  endforeach()
endforeach()
dune_instance_end()

list(FILTER DUNE_INSTANCE_GENERATED INCLUDE REGEX [[\.cc$]])
dune_add_test(NAME looptest
  SOURCES ${DUNE_INSTANCE_GENERATED}
)
dune_add_syntax_check(NAME looptest_syntax
  TYPES "_(int|float)\\.cc$"
  SOURCES ${DUNE_INSTANCE_GENERATED})
# no need to install looptest.hh, used by looptest*.cc only



set(TYPES
  char "unsigned char" "signed char"
  short int long "long long"
  "unsigned short" unsigned "unsigned long" "unsigned long long"
  bool
  float double "long double"
  std::complex<float> std::complex<double> "std::complex<long double>")

# Generate files with instantiations, external declarations, and also the
# invocations in the test for each instance.
dune_instance_begin(FILES standardtest.hh standardtest.cc)
foreach(SCALAR IN LISTS TYPES)
  dune_instance_add(ID "${SCALAR}" FILES standardtest_vector.cc)
endforeach()
dune_instance_end()

list(FILTER DUNE_INSTANCE_GENERATED INCLUDE REGEX [[\.cc$]])
dune_add_test(NAME standardtest
  SOURCES ${DUNE_INSTANCE_GENERATED}
)
dune_add_syntax_check(NAME standardtest_syntax
  TYPES "_(int|float)\\.cc$"
  SOURCES ${DUNE_INSTANCE_GENERATED})
# no need to install standardtest.hh, used by standardtest*.cc only


# as of Vc-1.3.2: Vc/common/simdarray.h:561: SimdArray<T, N> may only be used
# with T = { double, float, int32_t, uint32_t, int16_t, uint16_t }
set(VCTEST_TYPES std::int16_t std::uint16_t std::int32_t std::uint32_t float double)

# Generate files with instantiations, external declarations, and also the
# invocations in the test for each instance.
dune_instance_begin(FILES vcarraytest.hh vcarraytest.cc)
foreach(SCALAR IN LISTS VCTEST_TYPES)
  # list each scalar only once as rebind target
  dune_instance_add(TEMPLATE REBINDS ID "${SCALAR}")
  # a native-width number of lanes, and a non-power-of-two one if requested
  set(VC_LANES 4)
  if(DUNE_SIMD_EXTENDED_TESTS)
    list(APPEND VC_LANES 3)
  endif()
  foreach(LANES IN LISTS VC_LANES)
    dune_instance_add(ID "${SCALAR}_${LANES}")
    foreach(POINT IN ITEMS
        Type
        BinaryOpsScalarVector BinaryOpsVectorScalar
        BinaryOpsProxyVector BinaryOpsVectorProxy
        BinaryOpsMixedProxyVector BinaryOpsMixedVectorProxy)
      dune_instance_add(TEMPLATE POINT ID "${POINT}_${SCALAR}_${LANES}"
        FILES vctest_simdarray.cc vctest_simdmaskarray.cc
              vctest_fixedsizesimd.cc vctest_fixedsizesimdmask.cc)
    endforeach()
  endforeach()
endforeach()
dune_instance_end()
list(FILTER DUNE_INSTANCE_GENERATED INCLUDE REGEX [[\.cc$]])
dune_add_test(NAME vcarraytest
  SOURCES ${DUNE_INSTANCE_GENERATED}
  CMAKE_GUARD Vc_FOUND
)
add_dune_vc_flags(vcarraytest)
if(Vc_FOUND)
  dune_add_syntax_check(NAME vcarraytest_syntax VC
    POINTS "${SYNTAX_PROXY_POINTS}"
    TYPES "_(std_int16_t|float)(_4)?\\.cc$"
    SOURCES ${DUNE_INSTANCE_GENERATED})
endif()
# no need to install vcarraytest.hh, used by vctest*.cc only

# Generate files with instantiations, external declarations, and also the
# invocations in the test for each instance.
dune_instance_begin(FILES vcvectortest.hh vcvectortest.cc)
foreach(SCALAR IN LISTS VCTEST_TYPES)
  dune_instance_add(ID "${SCALAR}")
  foreach(POINT IN ITEMS
      Type
      BinaryOpsScalarVector BinaryOpsVectorScalar
      BinaryOpsProxyVector BinaryOpsVectorProxy
      BinaryOpsMixedProxyVector BinaryOpsMixedVectorProxy)
    dune_instance_add(TEMPLATE POINT ID "${POINT}_${SCALAR}"
      FILES vctest_vector.cc vctest_mask.cc)
  endforeach()
endforeach()
dune_instance_end()
list(FILTER DUNE_INSTANCE_GENERATED INCLUDE REGEX [[\.cc$]])
dune_add_test(NAME vcvectortest
  SOURCES ${DUNE_INSTANCE_GENERATED}
  CMAKE_GUARD Vc_FOUND
)
add_dune_vc_flags(vcvectortest)
if(Vc_FOUND)
  dune_add_syntax_check(NAME vcvectortest_syntax VC
    POINTS "${SYNTAX_PROXY_POINTS}"
    TYPES "_(std_int16_t|float)\\.cc$"
    SOURCES ${DUNE_INSTANCE_GENERATED})
endif()
# no need to install vcvectortest.hh, used by vctest*.cc only

# all arithmetic types except bool, as for standardtest
set(STDSIMDTEST_TYPES
  char "unsigned char" "signed char"
  short int long "long long"
  "unsigned short" unsigned "unsigned long" "unsigned long long"
  float double "long double")

# Generate files with instantiations, external declarations, and also the
# invocations in the test for each instance.
dune_instance_begin(FILES stdsimdtest.hh stdsimdtest.cc)
foreach(SCALAR IN LISTS STDSIMDTEST_TYPES)
  # list each scalar only once as rebind target
  dune_instance_add(TEMPLATE REBINDS ID "${SCALAR}")
  # the native ABI and a fixed size with a non-power-of-two number of lanes
  foreach(ABITAG IN ITEMS native fixed3)
    if(ABITAG STREQUAL "native")
      set(ABI "std::experimental::simd_abi::native<${SCALAR}>")
    else()
      set(ABI "std::experimental::simd_abi::fixed_size<3>")
    endif()
    dune_instance_add(ID "${SCALAR}_${ABITAG}")
    foreach(POINT IN ITEMS
        Type
        BinaryOpsScalarVector BinaryOpsVectorScalar
        BinaryOpsProxyVector BinaryOpsVectorProxy
        BinaryOpsMixedProxyVector BinaryOpsMixedVectorProxy)
      dune_instance_add(TEMPLATE POINT ID "${POINT}_${SCALAR}_${ABITAG}"
        FILES stdsimdtest_vector.cc stdsimdtest_mask.cc)
    endforeach()
  endforeach()
endforeach()
dune_instance_end()
list(FILTER DUNE_INSTANCE_GENERATED INCLUDE REGEX [[\.cc$]])
dune_add_test(NAME stdsimdtest
  SOURCES ${DUNE_INSTANCE_GENERATED}
  CMAKE_GUARD DUNE_HAVE_CXX_EXPERIMENTAL_SIMD
)
if(DUNE_HAVE_CXX_EXPERIMENTAL_SIMD)
  dune_add_syntax_check(NAME stdsimdtest_syntax STDSIMD
    POINTS "${SYNTAX_PROXY_POINTS}"
    TYPES "_(int|float)_native\\.cc$"
    SOURCES ${DUNE_INSTANCE_GENERATED})
endif()
# no need to install stdsimdtest.hh, used by stdsimdtest*.cc only
