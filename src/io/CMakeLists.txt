add_library(aqbrdb_io
    disk_access.cpp
    data_page.cpp
    storage_engine.cpp
)
target_include_directories(aqbrdb_io PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_io PUBLIC aqbrdb_core)
