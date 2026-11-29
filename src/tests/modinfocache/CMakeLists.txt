project(ModInfoCacheUnitTest)

set(SOURCES ModInfoCacheUnitTest.cpp)
qt_add_executable(${PROJECT_NAME} ${SOURCES})
add_test(NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME}
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.junit.xml,junitxml)
add_dependencies(${PROJECT_NAME} ModInfoCache)

target_link_libraries(${PROJECT_NAME} PUBLIC Qt6::Test Qt6::Sql ModInfoCache TestUtils)
set_target_properties(${PROJECT_NAME} PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)

if (NOT WIN32)
    # a zone with daylight saving, so a date stored or read as local time would shift
    set_tests_properties(${PROJECT_NAME} PROPERTIES ENVIRONMENT "TZ=Europe/Warsaw")
endif ()
