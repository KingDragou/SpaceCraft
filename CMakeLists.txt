cmake_minimum_required(VERSION 3.16)
project(SpaceCraft VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

file(GLOB_RECURSE CPP_SOURCES ${SRC_DIR}/*.cpp)
file(GLOB GL_C_SOURCES ${SRC_DIR}/*.c)

set(GLAD_SRC "")
if(EXISTS "${SRC_DIR}/glad.c")
  set(GLAD_SRC "${SRC_DIR}/glad.c")
  add_library(glad STATIC ${GLAD_SRC})
  target_include_directories(glad PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

list(FILTER GL_C_SOURCES EXCLUDE REGEX "glad\\.c$")

add_executable(${PROJECT_NAME} ${CPP_SOURCES} ${GL_C_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/include/glm
)

if(TARGET glad)
  target_link_libraries(${PROJECT_NAME} PRIVATE glad)
endif()

find_package(OpenGL REQUIRED)
if (OpenGL_FOUND)
  target_link_libraries(${PROJECT_NAME} PRIVATE OpenGL::GL)
endif()

find_package(glfw3 QUIET)
if (glfw3_FOUND)
  target_link_libraries(${PROJECT_NAME} PRIVATE glfw)
else()
  find_package(PkgConfig QUIET)
  if (PKG_CONFIG_FOUND)
    pkg_check_modules(GLFW3 REQUIRED glfw3)
    target_include_directories(${PROJECT_NAME} PRIVATE ${GLFW3_INCLUDE_DIRS})
    target_link_libraries(${PROJECT_NAME} PRIVATE ${GLFW3_LIBRARIES})
  endif()
endif()

find_package(ZLIB QUIET)
if(ZLIB_FOUND)
  target_link_libraries(${PROJECT_NAME} PRIVATE ZLIB::ZLIB)
else()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/include/zlib/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/include/zlib ${CMAKE_BINARY_DIR}/zlib_build)
    if(TARGET ZLIB::ZLIB)
      target_link_libraries(${PROJECT_NAME} PRIVATE ZLIB::ZLIB)
    elseif(TARGET zlibstatic)
      target_link_libraries(${PROJECT_NAME} PRIVATE zlibstatic)
    endif()
  endif()
endif()

option(BUILD_SHARED_LIBS "Build shared libraries" OFF)