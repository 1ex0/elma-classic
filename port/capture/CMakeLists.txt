# Tools that make the pictures of the READMEs, see gif.py. For the computer.
cmake_minimum_required( VERSION 3.20 )
project( elma_capture CXX )
if( NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release )
endif()
set( ELMA_SCREEN 1280x720 CACHE STRING "Size of the picture" )
include( ../game.cmake )

add_executable( film $<TARGET_OBJECTS:game> platform_film.cpp
	${PORT}/console.cpp ${PORT}/compat.cpp )
add_executable( mkride $<TARGET_OBJECTS:game> mkride.cpp
	${PORT}/../console/gba/tools/null_platform.cpp
	${PORT}/../console/gba/tools/sametrig.cpp ${PORT}/../console/gba/src/trig.cpp
	${PORT}/console.cpp ${PORT}/compat.cpp )
set_source_files_properties( ${PORT}/../console/gba/tools/sametrig.cpp
	PROPERTIES COMPILE_OPTIONS -fno-builtin )
foreach( T film mkride )
	target_include_directories( ${T} PRIVATE ${PORT}/shim )
	target_compile_definitions( ${T} PRIVATE ${DEFS} )
	target_compile_options( ${T} PRIVATE -std=gnu++17 ${FLAGS} )
endforeach()
target_compile_definitions( film PRIVATE ELMA_TESTHOOK )
