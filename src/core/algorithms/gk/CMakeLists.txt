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

set(NAME gk.eval)
desbordante_add_lib(NAME)
target_sources(${NAME} PRIVATE evaluation/eval_gk.cpp evaluation/validation.cpp
                               optimizations/neighborhood.cpp optimizations/pairing_filter.cpp
                               optimizations/subgraph_reduction.cpp)
target_link_libraries(${NAME} PRIVATE ${DESBORDANTE_PREFIX}::gk::key
                                     ${DESBORDANTE_PREFIX}::config spdlog::spdlog_header_only)

set(NAME gk.validator)
desbordante_add_lib(NAME STATIC)
target_sources(${NAME} PRIVATE gk_validator/gk_validator.cpp)
target_link_libraries(${NAME} PRIVATE ${DESBORDANTE_PREFIX}::algos
                                     ${DESBORDANTE_PREFIX}::config
                                     ${DESBORDANTE_PREFIX}::gk::eval
                                     ${DESBORDANTE_PREFIX}::gk::parser
                                     Boost::headers spdlog::spdlog_header_only)
