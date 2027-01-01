# Nintendo Switch homebrew build, see README.md. Needs devkitPro (switch-dev).
cmake_minimum_required( VERSION 3.20 )
project( elma C CXX ASM )

if( NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release )
endif()

set( ELMA_SCREEN 1280x720 ) # native
set( PORT_UPDATE ON )
include( ../../port/game.cmake )

nx_generate_nacp( elma.nacp NAME "Elasto Mania" AUTHOR "1ex0" VERSION "${PORT_VERSION}" )

# elma_test: scripted input and screenshots, see port/console_test.h
foreach( T elma elma_test )
	add_executable( ${T} $<TARGET_OBJECTS:game> platform_nx.cpp ${PORT}/console.cpp
		${PORT}/compat.cpp )
	target_include_directories( ${T} PRIVATE ${PORT}/shim )
	target_compile_definitions( ${T} PRIVATE ${DEFS} )
	target_compile_options( ${T} PRIVATE -std=gnu++17 ${FLAGS} )
	elma_update_sources( ${T} )
	nx_create_nro( ${T} ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg NACP elma.nacp )
endforeach()
target_compile_definitions( elma_test PRIVATE ELMA_TESTHOOK )
