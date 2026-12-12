set(NAME gk.graph)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE model/graph.cpp model/graph_builder.cpp)
target_link_libraries(${NAME} PRIVATE magic_enum::magic_enum spdlog::spdlog_header_only)

add_subdirectory(parser)

set(NAME gk.key)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE model/key.cpp)
target_link_libraries(${NAME} PRIVATE magic_enum::magic_enum spdlog::spdlog_header_only)
