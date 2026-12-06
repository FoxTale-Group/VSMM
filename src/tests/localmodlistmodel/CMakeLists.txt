project(LocalModListModelTests)

qt_add_executable(LocalModListModelUnitTest LocalModListModelUnitTest.cpp)
add_test(NAME LocalModListModelUnitTest COMMAND LocalModListModelUnitTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/LocalModListModelUnitTest.junit.xml,junitxml)
add_dependencies(LocalModListModelUnitTest LocalModListModel TestMocks TestUtils)
target_link_libraries(LocalModListModelUnitTest PUBLIC Qt6::Test LocalModListModel TestMocks TestUtils)

qt_add_executable(LocalModListModelIntegrationTest LocalModListModelIntegrationTest.cpp)
add_test(NAME LocalModListModelIntegrationTest COMMAND LocalModListModelIntegrationTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/LocalModListModelIntegrationTest.junit.xml,junitxml)
add_dependencies(LocalModListModelIntegrationTest LocalModListModel ModInfoCache ModStore Config GameMngr TestUtils)
target_link_libraries(LocalModListModelIntegrationTest PUBLIC
        Qt6::Test Qt6::Sql LocalModListModel ModInfoCache ModStore Config GameMngr TestUtils)

qt_add_executable(LocalModSortFilterModelUnitTest LocalModSortFilterModelUnitTest.cpp LocalModSortFilterModelTestUtils.hpp)
add_test(NAME LocalModSortFilterModelUnitTest COMMAND LocalModSortFilterModelUnitTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/LocalModSortFilterModelUnitTest.junit.xml,junitxml)
add_dependencies(LocalModSortFilterModelUnitTest LocalModListModel)
target_link_libraries(LocalModSortFilterModelUnitTest PUBLIC Qt6::Test LocalModListModel)

qt_add_executable(LocalModSortFilterModelIntegrationTest LocalModSortFilterModelIntegrationTest.cpp)
add_test(NAME LocalModSortFilterModelIntegrationTest COMMAND LocalModSortFilterModelIntegrationTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/LocalModSortFilterModelIntegrationTest.junit.xml,junitxml)
add_dependencies(LocalModSortFilterModelIntegrationTest LocalModListModel ModInfoCache ModStore Config GameMngr TestUtils)
target_link_libraries(LocalModSortFilterModelIntegrationTest PUBLIC
        Qt6::Test Qt6::Sql LocalModListModel ModInfoCache ModStore Config GameMngr TestUtils)

set_target_properties(LocalModListModelUnitTest LocalModListModelIntegrationTest
        LocalModSortFilterModelUnitTest LocalModSortFilterModelIntegrationTest PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
