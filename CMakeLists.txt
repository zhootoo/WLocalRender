cmake_minimum_required(VERSION 3.21)
project(RenderDemo VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick OpenGL)
qt_standard_project_setup()
qt_add_executable(RenderDemo
    src/main.cpp
    src/VideoFrame.h
    src/MockMediaEngine.h src/MockMediaEngine.cpp
    src/VideoItem.h src/VideoItem.cpp
    src/VideoRenderer.h src/VideoRenderer.cpp
    tests/SmokeTest.h tests/SmokeTest.cpp)
qt_add_resources(RenderDemo qml PREFIX "/" FILES qml/Main.qml)
target_link_libraries(RenderDemo PRIVATE Qt6::Quick Qt6::OpenGL)
