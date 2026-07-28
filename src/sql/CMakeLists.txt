add_library(aqbrdb_sql
    lexer.cpp
    parser.cpp
    plan_builder.cpp
    catalog.cpp
)
target_include_directories(aqbrdb_sql PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_sql PUBLIC
    aqbrdb_cache
    aqbrdb_exec
    aqbrdb_io
    aqbrdb_tree
)
