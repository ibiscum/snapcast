find_package(Catch2 3 QUIET)

if(NOT Catch2_FOUND)
  message(STATUS "Catch2 not found, fetching it")
  include(FetchContent)

  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.6.0 # or a later release
  )

  FetchContent_MakeAvailable(Catch2)
endif()

# Make test executable
set(TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/test_main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/logging_test_core.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/base64_test.cpp
    ${CMAKE_SOURCE_DIR}/common/stream_uri.cpp
    ${CMAKE_SOURCE_DIR}/common/base64.cpp
    ${CMAKE_SOURCE_DIR}/common/daemon.cpp
    ${CMAKE_SOURCE_DIR}/common/sample_format.cpp
    ${CMAKE_SOURCE_DIR}/common/utils/string_utils.cpp
    ${CMAKE_SOURCE_DIR}/common/utils/file_utils.cpp
    ${CMAKE_SOURCE_DIR}/server/authinfo.cpp
    # ${CMAKE_SOURCE_DIR}/server/jwt.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/control_error.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/properties.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/metadata.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/encoder_factory.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/null_encoder.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/pcm_encoder.cpp
    ${CMAKE_SOURCE_DIR}/client/decoder/null_decoder.cpp
    ${CMAKE_SOURCE_DIR}/client/decoder/pcm_decoder.cpp
    ${CMAKE_SOURCE_DIR}/client/client_connection.cpp
    ${CMAKE_SOURCE_DIR}/client/player/player.cpp
    ${CMAKE_SOURCE_DIR}/client/stream.cpp
    ${CMAKE_SOURCE_DIR}/common/resampler.cpp
    ${CMAKE_SOURCE_DIR}/client/time_provider.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/decoder_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/client_connection_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/codec_header_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/client_info_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/client_settings_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/daemon_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/double_buffer_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/endian_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/encoder_factory_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/encoder_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/error_code_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/error_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/file_utils_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/hello_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/json_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/logging_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/message_factory_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/player_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pcm_chunk_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pcm_device_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/publish_mdns_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/publish_zeroconf_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/popl_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/queue_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/resampler_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sample_format_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/server_settings_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/snap_exception_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/str_compat_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/string_utils_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_uri_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_defs_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_provider_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/utils_exec_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/version_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/wire_chunk_test.cpp)

if(AVAHI_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/browseZeroConf/browse_avahi.cpp
    ${CMAKE_SOURCE_DIR}/server/publishZeroConf/publish_avahi.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/browse_avahi_test.cpp)
  include_directories(${AVAHI_INCLUDE_DIRS})
endif()

if(BONJOUR_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/browseZeroConf/browse_bonjour.cpp
    ${CMAKE_SOURCE_DIR}/server/publishZeroConf/publish_bonjour.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/browse_bonjour_test.cpp)
endif()

if(FLAC_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/decoder/flac_decoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/flac_decoder_test.cpp)
  list(APPEND TEST_LIBRARIES ${FLAC_LIBRARIES})
  include_directories(${FLAC_INCLUDE_DIRS})
  link_directories(${FLAC_LIBRARY_DIRS})
endif()

if(OGG_FOUND)
  list(APPEND TEST_SOURCES ${CMAKE_SOURCE_DIR}/client/decoder/ogg_decoder.cpp)
  list(APPEND TEST_LIBRARIES ${OGG_LIBRARIES})
  include_directories(${OGG_INCLUDE_DIRS})
  link_directories(${OGG_LIBRARY_DIRS})
  if(TREMOR_FOUND)
    list(APPEND TEST_LIBRARIES ${TREMOR_LIBRARIES})
    include_directories(${TREMOR_INCLUDE_DIRS})
  elseif(VORBIS_FOUND)
    list(APPEND TEST_LIBRARIES ${VORBIS_LIBRARIES})
    include_directories(${VORBIS_INCLUDE_DIRS})
    link_directories(${VORBIS_LIBRARY_DIRS})
  endif()
endif()

if(SOXR_FOUND)
  list(APPEND TEST_LIBRARIES ${SOXR_LIBRARIES})
  include_directories(${SOXR_INCLUDE_DIRS})
  link_directories(${SOXR_LIBRARY_DIRS})
endif()

if(OPUS_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/decoder/opus_decoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/opus_decoder_test.cpp)
  list(APPEND TEST_LIBRARIES ${OPUS_LIBRARIES})
  include_directories(${OPUS_INCLUDE_DIRS})
  link_directories(${OPUS_LIBRARY_DIRS})
endif()

if(OGG_FOUND
   AND VORBIS_FOUND
   AND VORBISENC_FOUND)
  list(APPEND TEST_SOURCES ${CMAKE_SOURCE_DIR}/server/encoder/ogg_encoder.cpp)
  list(APPEND TEST_LIBRARIES ${VORBIS_LIBRARIES} ${VORBISENC_LIBRARIES}
       ${OGG_LIBRARIES})
  include_directories(${OGG_INCLUDE_DIRS} ${VORBIS_INCLUDE_DIRS}
                      ${VORBISENC_INCLUDE_DIRS})
  link_directories(${VORBIS_LIBRARY_DIRS})
  link_directories(${VORBISENC_LIBRARY_DIRS})
  link_directories(${OGG_LIBRARY_DIRS})
endif()

if(FLAC_FOUND)
  list(APPEND TEST_SOURCES ${CMAKE_SOURCE_DIR}/server/encoder/flac_encoder.cpp)
endif()

if(OPUS_FOUND)
  list(APPEND TEST_SOURCES ${CMAKE_SOURCE_DIR}/server/encoder/opus_encoder.cpp)
endif()

find_package(OpenSSL REQUIRED)

include_directories(SYSTEM ${Boost_INCLUDE_DIR})
include_directories(${CMAKE_SOURCE_DIR}/client)

add_executable(snapcast_test ${TEST_SOURCES})

if(ANDROID)
  target_link_libraries(snapcast_test log)
endif(ANDROID)

target_link_libraries(snapcast_test OpenSSL::Crypto OpenSSL::SSL)
target_link_libraries(snapcast_test Catch2::Catch2WithMain Catch2::Catch2)
target_link_libraries(snapcast_test spdlog::spdlog fmt::fmt)
if(TEST_LIBRARIES)
  target_link_libraries(snapcast_test ${TEST_LIBRARIES})
endif()
