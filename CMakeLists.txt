cmake_minimum_required(VERSION 3.19.0)
project(excel_formula VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
add_definitions(-D"_UNICODE")
add_definitions(-D"UNICODE")

if ( MSVC )
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4251 /bigobj /utf-8")
    add_definitions(-D"BUILD_SHARED_LIBS=NO")
else()	
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-volatile")
endif()

find_package(pegtl CONFIG REQUIRED)

set(INCLUDE_SRC_DIR ${CMAKE_CURRENT_LIST_DIR})

INCLUDE_DIRECTORIES(${INCLUDE_SRC_DIR})
LINK_DIRECTORIES(${CMAKE_LIBRARY_PATH})


set(SRC_LIST excel_formula.cpp)

add_executable(${PROJECT_NAME} ${SRC_LIST})

target_link_libraries(
	${PROJECT_NAME} 
	PRIVATE
	taocpp::pegtl	
)

