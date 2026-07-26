add_library(aqbrdb_exec
    table_walker.cpp
    disk_table.cpp
    filter_step.cpp
    column_picker.cpp
    join_matcher.cpp
    disk_sorter.cpp
    index_probe.cpp
)
target_include_directories(aqbrdb_exec PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_exec PUBLIC aqbrdb_tree)
