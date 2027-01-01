# Copyright Alexander Grund 2019-2026
#
# Distributed under the Boost Software License, Version 1.0.
# See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt

find_package(Boost 1.63 REQUIRED COMPONENTS unit_test_framework thread)

add_library(TurtleTestMain INTERFACE)
target_link_libraries(TurtleTestMain INTERFACE Boost::unit_test_framework Boost::disable_autolinking)
target_compile_definitions(TurtleTestMain INTERFACE BOOST_AUTO_TEST_MAIN)
# Heuristically guess if we are compiling against dynamic boost
if(NOT Boost_USE_STATIC_LIBS AND Boost_UNIT_TEST_FRAMEWORK_LIBRARY AND NOT Boost_UNIT_TEST_FRAMEWORK_LIBRARY MATCHES "\\${CMAKE_STATIC_LIBRARY_SUFFIX}\$")
    target_compile_definitions(TurtleTestMain INTERFACE BOOST_TEST_DYN_LINK)
endif()
# Enable warnings
option(TURTLE_WERROR "Treat warnings as errors" ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(TurtleTestMain INTERFACE -Wall -Wextra -pedantic)
  include(CheckCXXCompilerFlag)
  # Common warning to check for consistent use of override/final
  check_cxx_compiler_flag(-Wsuggest-override TURTLE_CXX_SUGGEST_OVERRIDE)
  if(TURTLE_CXX_SUGGEST_OVERRIDE)
    # Prior to GCC 9.2 "final" was not considered "override"
    if(NOT (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.2))
      target_compile_options(TurtleTestMain INTERFACE -Wsuggest-override)
    endif()
  endif()
  check_cxx_compiler_flag(-Wunused-function TURTLE_CXX_UNUSED_FUNCTION)
  if(TURTLE_CXX_UNUSED_FUNCTION)
    target_compile_options(TurtleTestMain INTERFACE -Wno-unused-function)
  endif()
  if(TURTLE_WERROR)
    check_cxx_compiler_flag(-Wdeprecated-declarations TURTLE_CXX_DEPRECATED_DECLARATIONS)
    if(TURTLE_CXX_DEPRECATED_DECLARATIONS)
      target_compile_options(TurtleTestMain INTERFACE -Wno-error=deprecated-declarations)
    endif()
    target_compile_options(TurtleTestMain INTERFACE -Werror)
  endif()
elseif(MSVC)
  target_compile_options(TurtleTestMain INTERFACE /W4)
  if(TURTLE_WERROR)
    target_compile_options(TurtleTestMain INTERFACE /WX)
  endif()
endif()

# Regular unit tests in variations
file(GLOB_RECURSE testFiles CONFIGURE_DEPENDS test_*.cpp)
# Multi-threading tests only make sense with MOCK_THREAD_SAFE and are added separately below
list(REMOVE_ITEM testFiles "${CMAKE_CURRENT_SOURCE_DIR}/test_thread_safety.cpp")
set(testsUsingUndefinedCPP test_actions_on_function test_integration)
foreach(testFile IN LISTS testFiles)
  get_filename_component(name ${testFile} NAME_WE)

  foreach(testVariant IN ITEMS "" _use_conversions _thread_safe)
    set(curName ${name}${testVariant})
    add_executable(${curName} ${testFile})
    if(name IN_LIST testsUsingUndefinedCPP)
      target_sources(${curName} PRIVATE undefined.cpp)
    endif()
    target_link_libraries(${curName} PRIVATE turtle::turtle TurtleTestMain)
    add_test(NAME ${curName} COMMAND ${curName})
    if(testFile MATCHES "test_fail.*")
      set_tests_properties(${curName} PROPERTIES WILL_FAIL TRUE)
    endif()
  endforeach()

  target_compile_definitions(${name}_use_conversions PRIVATE MOCK_USE_CONVERSIONS)

  target_link_libraries(${name}_thread_safe PRIVATE Boost::thread)
  target_compile_definitions(${name}_thread_safe PRIVATE MOCK_THREAD_SAFE)
endforeach()

# Multi-threading tests. Only built with MOCK_THREAD_SAFE as they do not make sense otherwise
add_executable(test_thread_safety test_thread_safety.cpp)
target_link_libraries(test_thread_safety PRIVATE turtle::turtle TurtleTestMain Boost::thread)
target_compile_definitions(test_thread_safety PRIVATE MOCK_THREAD_SAFE)
add_test(NAME test_thread_safety COMMAND test_thread_safety)
# Guard against deadlocks hanging the test suite forever
set_tests_properties(test_thread_safety PROPERTIES TIMEOUT 120)

set_tests_properties(test_error_policy PROPERTIES
                     PASS_REGULAR_EXPRESSION "untriggered expectation: f_unfullfilled")
set_tests_properties(test_fail_error_policy_passpoint PROPERTIES
                     WILL_FAIL FALSE # Revert this to only check the output
                     PASS_REGULAR_EXPRESSION [[test_fail_error_policy_passpoint.cpp\(17\):.*last checkpoint]])

# Link test only to check for a regression: a MOCK_FUNCTION defined in a header and
# included from several translation units must not cause duplicate-symbol errors.
add_executable(link-test_defined EXCLUDE_FROM_ALL test_exception.cpp defined_1.cpp defined_2.cpp)
target_link_libraries(link-test_defined PRIVATE turtle::turtle TurtleTestMain)
add_test(NAME link-test_defined COMMAND "${CMAKE_COMMAND}" --build ${CMAKE_BINARY_DIR} --target link-test_defined --config $<CONFIG>)

# Should fail to compile
file(GLOB_RECURSE compileFailureTestFiles CONFIGURE_DEPENDS fail_*.cpp)
foreach(testFile IN LISTS compileFailureTestFiles)
  get_filename_component(name ${testFile} NAME_WE)

  add_library(${name} STATIC EXCLUDE_FROM_ALL ${testFile})
  target_link_libraries(${name} turtle::turtle)
  add_test(NAME compile-${name} COMMAND "${CMAKE_COMMAND}" --build ${CMAKE_BINARY_DIR} --target ${name} --config $<CONFIG>)
  set_tests_properties(compile-${name} PROPERTIES WILL_FAIL TRUE)
endforeach()
set_tests_properties(compile-fail_constraint_same_value_of_wrong_type PROPERTIES
                     WILL_FAIL FALSE # Revert this to only check the output
                     PASS_REGULAR_EXPRESSION "Type used for mock::same is incompatible with actual type")

# Examples are runnable tests
file(GLOB_RECURSE exampleFiles CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/doc/example/*.cpp)
foreach(testFile IN LISTS exampleFiles)
  get_filename_component(name ${testFile} NAME_WE)
  set(name "example_${name}")
  add_executable(${name} ${testFile})
  target_link_libraries(${name} PRIVATE turtle::turtle TurtleTestMain)
  add_test(NAME ${name} COMMAND ${name})
endforeach()

file(GLOB_RECURSE exampleTargetFiles CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/doc/example/*.hpp)
foreach(name IN ITEMS customization getting_started motivation rationale)
  target_sources(example_${name} PUBLIC ${exampleTargetFiles})
endforeach()

# Expected to trigger a mock failure
set_tests_properties(example_rationale PROPERTIES WILL_FAIL TRUE PASS_REGULAR_EXPRESSION "Exception thrown but should not")
foreach(name IN ITEMS example_patterns_async_call)
  target_link_libraries(${name} PRIVATE Boost::thread)
  target_compile_definitions(${name} PRIVATE MOCK_THREAD_SAFE BOOST_THREAD_USES_MOVE)
endforeach()

# Compile benchmarks
file(GLOB_RECURSE benchFiles CONFIGURE_DEPENDS bench_*.cpp)
foreach(testFile IN LISTS benchFiles)
  get_filename_component(name ${testFile} NAME_WE)
  add_executable(${name} EXCLUDE_FROM_ALL ${testFile})
  target_link_libraries(${name} PRIVATE turtle::turtle TurtleTestMain)
  add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}" --build ${CMAKE_BINARY_DIR} --target ${name} --config $<CONFIG>)
endforeach()
