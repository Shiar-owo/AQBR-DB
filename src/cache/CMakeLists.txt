add_library(aqbrdb_cache
    aqbr_evictor.cpp
    clock_evictor.cpp
    fifo_evictor.cpp
    lru_evictor.cpp
    page_pool.cpp
)
target_include_directories(aqbrdb_cache PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(aqbrdb_cache PUBLIC aqbrdb_io)
