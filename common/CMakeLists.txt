set(SOURCES resampler.cpp sample_format.cpp base64.cpp stream_uri.cpp
            utils/string_utils.cpp utils/file_utils.cpp)

if(NOT WIN32 AND NOT ANDROID)
  list(APPEND SOURCES daemon.cpp)
endif()

if(SOXR_FOUND)
  include_directories(${SOXR_INCLUDE_DIRS})
endif(SOXR_FOUND)

add_library(common STATIC ${SOURCES})
target_link_libraries(common PUBLIC nlohmann_json::nlohmann_json spdlog::spdlog fmt::fmt)

if(ANDROID)
  target_link_libraries(common PRIVATE soxr::soxr)
elseif(SOXR_FOUND)
  target_link_libraries(common PRIVATE ${SOXR_LIBRARIES})
endif()
