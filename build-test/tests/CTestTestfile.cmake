# CMake generated Testfile for 
# Source directory: /home/alexowo/UNSA/Proyectos/DinoDB/tests
# Build directory: /home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_storage_full[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_buffer_manager[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_bplus_tree[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_buffer_metrics[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_query_basic[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_query_join[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_query_sort[1]_include.cmake")
include("/home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_query_index[1]_include.cmake")
subdirs("../_deps/googletest-build")
