# Nintendo 3DS homebrew build, see README.md. Needs devkitPro (3ds-dev).
cmake_minimum_required( VERSION 3.20 )
project( elma C CXX ASM )
if( NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release )
endif()

set( ELMA_SCREEN 400x240 ) # native
set( PORT_UPDATE ON )
include( ../../port/game.cmake )
list( APPEND DEFS CON_SECONDSCREEN )

ctr_generate_smdh( OUTPUT elma.smdh NAME "Elasto Mania" AUTHOR "1ex0"
	DESCRIPTION "Unofficial port of Elasto Mania, version ${PORT_VERSION}"
	ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon.png )

# elma_test: scripted input and screenshots, see port/console_test.h
foreach( T elma elma_test )
	add_executable( ${T} $<TARGET_OBJECTS:game> platform_3ds.cpp bottom.cpp
		${PORT}/console.cpp ${PORT}/compat.cpp )
	target_include_directories( ${T} PRIVATE ${PORT}/shim )
	target_compile_definitions( ${T} PRIVATE ${DEFS} )
	target_compile_options( ${T} PRIVATE -std=gnu++17 ${FLAGS} )
	elma_update_sources( ${T} )
	ctr_create_3dsx( ${T} SMDH elma.smdh )
endforeach()
target_compile_definitions( elma_test PRIVATE ELMA_TESTHOOK )
