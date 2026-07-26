add_library(aqbrdb_tree
    btree_index.cpp
)
target_include_directories(aqbrdb_tree PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_tree PUBLIC aqbrdb_cache)
