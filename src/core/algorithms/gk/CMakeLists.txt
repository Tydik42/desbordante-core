set(NAME gk.graph)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE model/graph.cpp model/graph_metadata.cpp model/graph_builder.cpp
                               model/descriptors.cpp)
target_link_libraries(${NAME} PRIVATE magic_enum::magic_enum spdlog::spdlog_header_only)

set(NAME gk.parser)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE parser/graph_parser.cpp parser/csv_reader.cpp)
target_link_libraries(${NAME} PRIVATE ${DESBORDANTE_PREFIX}::gk::graph spdlog::spdlog_header_only)

set(NAME gk.key)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE model/key.cpp)
target_link_libraries(${NAME} PRIVATE ${DESBORDANTE_PREFIX}::gk::graph spdlog::spdlog_header_only)
