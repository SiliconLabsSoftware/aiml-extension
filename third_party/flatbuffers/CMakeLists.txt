###############
# Flatbuffers #
###############

add_library(flatbuffers_v25 INTERFACE)
target_include_directories(flatbuffers_v25 INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
