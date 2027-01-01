find_package(Catch2 3 QUIET)

if(NOT Catch2_FOUND)
  message(STATUS "Catch2 not found, fetching it")
  include(FetchContent)

  FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1 # or a later release
  )

  FetchContent_MakeAvailable(Catch2)
endif()

# Make test executable
set(TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/test_main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/logging_test_core.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/base64_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/authinfo_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/config_test.cpp
    ${CMAKE_SOURCE_DIR}/common/stream_uri.cpp
    ${CMAKE_SOURCE_DIR}/common/base64.cpp
    ${CMAKE_SOURCE_DIR}/common/daemon.cpp
    ${CMAKE_SOURCE_DIR}/common/sample_format.cpp
    ${CMAKE_SOURCE_DIR}/common/utils/string_utils.cpp
    ${CMAKE_SOURCE_DIR}/common/utils/file_utils.cpp
    ${CMAKE_SOURCE_DIR}/server/authinfo.cpp
    ${CMAKE_SOURCE_DIR}/server/config.cpp
    ${CMAKE_SOURCE_DIR}/server/control_session_tcp.cpp
    ${CMAKE_SOURCE_DIR}/server/control_server.cpp
    ${CMAKE_SOURCE_DIR}/server/control_session_http.cpp
    ${CMAKE_SOURCE_DIR}/server/control_session_ws.cpp
    ${CMAKE_SOURCE_DIR}/server/jwt.cpp
    ${CMAKE_SOURCE_DIR}/server/stream_session.cpp
    ${CMAKE_SOURCE_DIR}/server/stream_server.cpp
    ${CMAKE_SOURCE_DIR}/server/stream_session_tcp.cpp
    ${CMAKE_SOURCE_DIR}/server/stream_session_ws.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/control_error.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/properties.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/metadata.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/pcm_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/process_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/pipe_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/stream_control.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/stream_manager.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/watchdog.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/tcp_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/airplay_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/file_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/librespot_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/meta_stream.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/encoder_factory.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/null_encoder.cpp
    ${CMAKE_SOURCE_DIR}/server/encoder/pcm_encoder.cpp
    ${CMAKE_SOURCE_DIR}/client/decoder/null_decoder.cpp
    ${CMAKE_SOURCE_DIR}/client/decoder/pcm_decoder.cpp
    ${CMAKE_SOURCE_DIR}/client/client_connection.cpp
    ${CMAKE_SOURCE_DIR}/client/controller.cpp
    ${CMAKE_SOURCE_DIR}/client/snapclient_pcm.cpp
    ${CMAKE_SOURCE_DIR}/client/snapclient_strings.cpp
    ${CMAKE_SOURCE_DIR}/client/player/player.cpp
    ${CMAKE_SOURCE_DIR}/client/player/file_player.cpp
    ${CMAKE_SOURCE_DIR}/client/stream.cpp
    ${CMAKE_SOURCE_DIR}/common/resampler.cpp
    ${CMAKE_SOURCE_DIR}/client/time_provider.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/decoder_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/airplay_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/asio_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/client_connection_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/codec_header_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/controller_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/control_session_tcp_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/control_server_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/control_session_ws_test.cpp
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
    ${CMAKE_CURRENT_SOURCE_DIR}/file_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/hello_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/image_cache_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/json_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/jsonrpcpp_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/jwt_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/logging_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/message_factory_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/metadata_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/meta_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/player_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pcm_chunk_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pcm_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pcm_device_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipe_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/properties_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/process_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/popl_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/queue_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/resampler_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/sample_format_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/snapclient_pcm_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/snapclient_strings_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/server_settings_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/server_settings_auth_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/snap_exception_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/str_compat_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/string_utils_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_uri_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_session_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_control_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_manager_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_server_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_session_tcp_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stream_session_ws_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tcp_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/librespot_stream_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_defs_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/throw_expectation_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_provider_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/time_message_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/utils_exec_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/version_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/watchdog_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/wire_chunk_test.cpp)

if(AVAHI_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/browseZeroConf/browse_avahi.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/browse_avahi_test.cpp
    ${CMAKE_SOURCE_DIR}/server/publishZeroConf/publish_avahi.cpp)
  include_directories(${AVAHI_INCLUDE_DIRS})
endif()

if(ALSA_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/player/alsa_player.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/alsa_player_test.cpp
    ${CMAKE_SOURCE_DIR}/server/streamreader/alsa_stream.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/alsa_stream_test.cpp)
  list(APPEND TEST_LIBRARIES ${ALSA_LIBRARIES})
  include_directories(${ALSA_INCLUDE_DIRS})
endif()

if(JACK_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/server/streamreader/jack_stream.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/jack_stream_test.cpp)
  list(APPEND TEST_LIBRARIES ${JACK_LINK_LIBRARIES})
  include_directories(${JACK_INCLUDE_DIRS})
endif()

if(PIPEWIRE_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/server/streamreader/pipewire_stream.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pipewire_stream_test.cpp)
  list(APPEND TEST_LIBRARIES ${PIPEWIRE_LIBRARIES})
  include_directories(SYSTEM ${PIPEWIRE_INCLUDE_DIRS})
  if(EXISTS "${PIPEWIRE_INCLUDE_DIRS}/../spa-0.2")
    include_directories(SYSTEM ${PIPEWIRE_INCLUDE_DIRS}/../spa-0.2)
  endif()
  link_directories(${PIPEWIRE_LIBRARY_DIRS})
endif()

if(BONJOUR_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/browseZeroConf/browse_bonjour.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/browse_bonjour_test.cpp)
endif()

if(FLAC_FOUND)
  list(
    APPEND
    TEST_SOURCES
    ${CMAKE_SOURCE_DIR}/client/decoder/flac_decoder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/flac_decoder_test.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/flac_encoder_test.cpp)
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

if(EXPAT_FOUND)
  list(APPEND TEST_LIBRARIES ${EXPAT_LIBRARIES})
  include_directories(${EXPAT_INCLUDE_DIRS})
  link_directories(${EXPAT_LIBRARY_DIRS})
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
include_directories(${CMAKE_SOURCE_DIR}/server)

add_executable(snapcast_test ${TEST_SOURCES})
target_compile_definitions(snapcast_test PRIVATE SNAPCAST_TEST_HOOKS)

if(ANDROID)
  target_link_libraries(snapcast_test log)
endif(ANDROID)

target_link_libraries(snapcast_test OpenSSL::Crypto OpenSSL::SSL)
target_link_libraries(snapcast_test Catch2::Catch2WithMain Catch2::Catch2)
target_link_libraries(snapcast_test spdlog::spdlog fmt::fmt)
if(TEST_LIBRARIES)
  target_link_libraries(snapcast_test ${TEST_LIBRARIES})
endif()

add_executable(stream_removal_integration_test ${CMAKE_CURRENT_SOURCE_DIR}/stream_removal_test.cpp)
target_link_libraries(stream_removal_integration_test Catch2::Catch2WithMain Catch2::Catch2)

add_executable(
  connection_lifecycle_integration_test
  ${CMAKE_CURRENT_SOURCE_DIR}/connection_lifecycle_integration_test.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/integration_test_utils.cpp)
target_link_libraries(connection_lifecycle_integration_test Catch2::Catch2WithMain Catch2::Catch2)
if(FLAC_FOUND)
  target_link_libraries(connection_lifecycle_integration_test ${FLAC_LIBRARIES})
endif()
