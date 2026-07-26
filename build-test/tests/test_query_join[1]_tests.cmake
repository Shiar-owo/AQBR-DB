add_test([=[QueryWeek12Test.NestedLoopJoin]=]  /home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests/test_query_join [==[--gtest_filter=QueryWeek12Test.NestedLoopJoin]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[QueryWeek12Test.NestedLoopJoin]=]  PROPERTIES WORKING_DIRECTORY /home/alexowo/UNSA/Proyectos/DinoDB/build-test/tests SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==])
set(  test_query_join_TESTS QueryWeek12Test.NestedLoopJoin)
