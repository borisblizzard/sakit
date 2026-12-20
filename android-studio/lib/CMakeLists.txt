cmake_minimum_required(VERSION 4.0.2)
set(CMAKE_VERBOSE_MAKEFILE on)

project(sakit)

include("../../../hltypes/android-studio/generic/CMakeLists.txt")

file(
	GLOB_RECURSE CppSrc
	"../../src/*.c"
	"../../src/*.cpp"
)

add_library(sakit STATIC ${CppSrc})

include_directories(AFTER "../../../gtypes/include")
include_directories(AFTER "../../../hltypes/include")

add_definitions(
	-DSAKIT_EXPORTS
)

target_link_libraries(
	sakit
)
