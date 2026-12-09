cmake_minimum_required(VERSION 3.15)
project(MyArtApp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

find_package(Ultralight REQUIRED)

# Copy the assets folder into the build directory
file(COPY ${CMAKE_SOURCE_DIR}/assets
     DESTINATION ${CMAKE_BINARY_DIR})
add_executable(MyArtApp main.cpp gl.c include/miniz/miniz.c DrawingLayer.cpp Brush.cpp Util.cpp include/lodepng/lodepng.cpp include/pugixml/pugixml.cpp Project.cpp BrushListController.cpp)   # <-- this line must have real files
target_include_directories(MyArtApp PRIVATE include/)
target_include_directories(MyArtApp PRIVATE include/miniz)
target_include_directories(MyArtApp PRIVATE include/lodepng)
target_include_directories(MyArtApp PRIVATE include/pugixml)


find_package(GLEW REQUIRED)
target_link_libraries(MyArtApp PRIVATE GLEW::GLEW)

find_package(glfw3 REQUIRED)
target_link_libraries(MyArtApp PRIVATE glfw)

target_link_libraries(MyArtApp PRIVATE GL)
target_link_libraries(MyArtApp PRIVATE Ultralight::AppCore)
ultralight_copy_runtime_files(MyArtApp)