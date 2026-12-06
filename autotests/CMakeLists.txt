ecm_add_tests(
    pofiletest.cpp
    checkstest.cpp
    glossarytest.cpp
    translationmemorytest.cpp
    LINK_LIBRARIES poreviewcore Qt6::Test
)

ecm_add_test(mainwindowtest.cpp
    LINK_LIBRARIES poreviewapp Qt6::Test
)

ecm_add_test(clitest.cpp
    LINK_LIBRARIES poreviewcli Qt6::Test
)

ecm_add_tests(
    entrymodeltest.cpp
    userjourneytest.cpp
    LINK_LIBRARIES poreviewapp Qt6::Test
)

add_test(NAME po-review-check-list COMMAND po-review-check --list-checks)
set_tests_properties(po-review-check-list PROPERTIES PASS_REGULAR_EXPRESSION "script-mix\t")
add_test(NAME po-review-check-sample COMMAND po-review-check ${CMAKE_CURRENT_SOURCE_DIR}/data/sample_ur.po)
set_tests_properties(po-review-check-sample PROPERTIES PASS_REGULAR_EXPRESSION "1 error, 3 warnings in 1 file")
add_test(NAME po-review-check-clean COMMAND po-review-check ${CMAKE_CURRENT_SOURCE_DIR}/data/tm)
