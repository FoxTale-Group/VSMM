project(ModSortFilterModelTests)

qt_add_executable(ModSortFilterModelUnitTest ModSortFilterModelUnitTest.cpp ModSortFilterModelTestUtils.hpp)
add_test(NAME ModSortFilterModelUnitTest COMMAND ModSortFilterModelUnitTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/ModSortFilterModelUnitTest.junit.xml,junitxml)
add_dependencies(ModSortFilterModelUnitTest ModSortFilterModel)
target_link_libraries(ModSortFilterModelUnitTest PUBLIC Qt6::Test ModSortFilterModel)

qt_add_executable(ModSortFilterModelIntegrationTest ModSortFilterModelIntegrationTest.cpp)
add_test(NAME ModSortFilterModelIntegrationTest COMMAND ModSortFilterModelIntegrationTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/ModSortFilterModelIntegrationTest.junit.xml,junitxml)
add_dependencies(ModSortFilterModelIntegrationTest ModSortFilterModel ModListModel ModStore Config GameMngr TestUtils)
target_link_libraries(ModSortFilterModelIntegrationTest PUBLIC
        Qt6::Test ModSortFilterModel ModListModel ModStore Config GameMngr TestUtils)

set_target_properties(ModSortFilterModelUnitTest ModSortFilterModelIntegrationTest PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
