cmake_minimum_required(VERSION 3.16)

if (DEFINED ESP_PLATFORM)
  # idf component
  idf_component_register(
      SRC_DIRS src/utils src/libhelix-aac src/libhelix-mp3
      INCLUDE_DIRS src src/utils src/libhelix-aac src/libhelix-mp3
  #    REQUIRES arduino-esp32
  )

  target_compile_options(${COMPONENT_LIB} PUBLIC -Wno-error -Wno-format -Wno-unused-variable -DESP32 -DUSE_DEFAULT_STDLIB)

  else()

  # set the project name
  project(arduino_helix)

  # lots of warnings and all warnings as errors
  ## add_compile_options(-Wall -Wextra )
  set(CMAKE_CXX_STANDARD 17)

  option(MP3_EXAMPLES "build examples" OFF)
  # desktop tests, see the "Desktop Tests" chapter in README.md
  option(HELIX_BUILD_TESTS "build the desktop tests (run them with ctest)" OFF)
  option(HELIX_SANITIZE "build the library and the tests with AddressSanitizer and UBSan" OFF)
  option(HELIX_FUZZ "build the fuzz target (libFuzzer with clang, standalone driver otherwise)" OFF)
  set(HELIX_REPORTER_AAC "" CACHE FILEPATH "optional: ADTS file with a partial last frame (issue #44) for host_suite")
  set(HELIX_AUDIO_TOOLS_DIR "" CACHE PATH "optional: arduino-audio-tools checkout (its tests-cmake must be built) for host_suite")

  if (HELIX_SANITIZE)
    # must be set before the targets are created
    set(HELIX_SAN_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
    add_compile_options(${HELIX_SAN_FLAGS})
    add_link_options(${HELIX_SAN_FLAGS})
  endif()

  file(GLOB_RECURSE SRC_LIST_C CONFIGURE_DEPENDS  "${PROJECT_SOURCE_DIR}/src/*.c" )
  file(GLOB_RECURSE SRC_LIST_CPP CONFIGURE_DEPENDS  "${PROJECT_SOURCE_DIR}/src/*.cpp" )

  if (HELIX_SANITIZE)
    # the libhelix C code relies on wrap-around of signed shifts and arithmetic
    # (fixed-point DSP): those two checks are off for the C sources only
    set_source_files_properties(${SRC_LIST_C} PROPERTIES COMPILE_OPTIONS "-fno-sanitize=shift,signed-integer-overflow")
  endif()

  # define libraries
  add_library (arduino_helix ${SRC_LIST_C} ${SRC_LIST_CPP})

  # prevent compile errors
  target_compile_options(arduino_helix PRIVATE -DUSE_DEFAULT_STDLIB -DHELIX_LOGGING_ACTIVE=0)

  # define location for header files
  target_include_directories(arduino_helix PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src/libhelix-mp3 ${CMAKE_CURRENT_SOURCE_DIR}/src/libhelix-aac )

  if (HELIX_BUILD_TESTS OR HELIX_FUZZ)
    enable_testing()
    find_program(HELIX_FFMPEG ffmpeg)
    # the host test sources use the logging stubs and the std algorithms
    set(HELIX_TEST_FLAGS -DUSE_DEFAULT_STDLIB -DHELIX_LOGGING_ACTIVE=0
        -include ${CMAKE_CURRENT_SOURCE_DIR}/tests/host/host_stubs.h)
  endif()

  if (HELIX_BUILD_TESTS)
    # unit checks
    add_executable(helix_offset_check tests/host/offset_check.cpp)
    add_executable(helix_stall_random tests/host/stall_random.cpp)
    add_executable(helix_inactive_write tests/host/inactive_write.cpp)
    foreach(t helix_offset_check helix_stall_random helix_inactive_write)
      target_link_libraries(${t} arduino_helix)
      target_compile_options(${t} PRIVATE ${HELIX_TEST_FLAGS})
    endforeach()
    add_test(NAME offset_check COMMAND helix_offset_check)
    add_test(NAME stall_random COMMAND helix_stall_random)
    # a hang shows up as a timeout
    add_test(NAME inactive_write COMMAND helix_inactive_write)
    set_tests_properties(inactive_write PROPERTIES TIMEOUT 30)

    # decoder suite: builds its own decoders with the same options and needs
    # ffmpeg (to create the inputs and the reference output) and python3
    find_program(HELIX_PYTHON python3)
    if (HELIX_FFMPEG AND HELIX_PYTHON)
      add_test(NAME host_suite COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/host/run_tests.sh)
      # optional inputs: see the "Desktop Tests" documentation
      set(HELIX_SUITE_ENV "")
      if (HELIX_SANITIZE)
        list(APPEND HELIX_SUITE_ENV "SANITIZE=1")
      endif()
      if (HELIX_REPORTER_AAC)
        list(APPEND HELIX_SUITE_ENV "REPORTER_AAC=${HELIX_REPORTER_AAC}")
      endif()
      if (HELIX_AUDIO_TOOLS_DIR)
        list(APPEND HELIX_SUITE_ENV "AUDIO_TOOLS_DIR=${HELIX_AUDIO_TOOLS_DIR}")
      endif()
      if (HELIX_SUITE_ENV)
        set_tests_properties(host_suite PROPERTIES ENVIRONMENT "${HELIX_SUITE_ENV}")
      endif()
    else()
      message(STATUS "host_suite not added: needs ffmpeg and python3")
    endif()
  endif()

  if (HELIX_FUZZ)
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      # libFuzzer provides main()
      add_executable(helix_fuzz tests/fuzz/fuzz_decode.cpp)
      target_compile_options(helix_fuzz PRIVATE -fsanitize=fuzzer)
      target_link_options(helix_fuzz PRIVATE -fsanitize=fuzzer)
    else()
      add_executable(helix_fuzz tests/fuzz/fuzz_decode.cpp tests/fuzz/fuzz_main.cpp)
    endif()
    target_link_libraries(helix_fuzz arduino_helix)
    target_compile_options(helix_fuzz PRIVATE ${HELIX_TEST_FLAGS})
    # short smoke run; longer runs: helix_fuzz -runs=1000000 [corpus files]
    add_test(NAME fuzz_smoke COMMAND helix_fuzz -runs=500 -seed=1)
    # mutations of valid AAC/MP3 streams (needs ffmpeg)
    if (HELIX_FFMPEG)
      add_test(NAME fuzz_corpus COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz/run_fuzz.sh $<TARGET_FILE:helix_fuzz> 300 2)
    endif()
  endif()

  # build examples
  if(MP3_EXAMPLES)
    add_subdirectory( "${CMAKE_CURRENT_SOURCE_DIR}/examples/output_mp3")
    add_subdirectory( "${CMAKE_CURRENT_SOURCE_DIR}/examples/output_aac")
  endif()
endif()