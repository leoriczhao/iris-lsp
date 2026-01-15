cmake_minimum_required(VERSION 3.16)
project(iris VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(IRIS_SOURCES src/client.cpp)

add_library(iris_static STATIC ${IRIS_SOURCES})
set_target_properties(iris_static PROPERTIES OUTPUT_NAME iris)
target_include_directories(iris_static 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(iris_static PRIVATE pthread)

add_library(iris_shared SHARED ${IRIS_SOURCES})
set_target_properties(iris_shared PROPERTIES 
    OUTPUT_NAME iris
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
)
target_include_directories(iris_shared 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(iris_shared PRIVATE pthread)

add_library(iris ALIAS iris_static)

add_executable(iris_example examples/basic.cpp)
target_link_libraries(iris_example iris_static)

install(TARGETS iris_static iris_shared EXPORT irisTargets
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/iris DESTINATION include)
install(EXPORT irisTargets
    FILE irisConfig.cmake
    NAMESPACE iris::
    DESTINATION lib/cmake/iris
)
