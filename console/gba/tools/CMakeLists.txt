# Host tools of the GBA port. They contain the whole game (without a window)
# and use it to prerender the levels, at the scale of the GBA: 24 pixels for a
# meter, half of the original.
cmake_minimum_required( VERSION 3.20 )
project( elma_gba_tools CXX )
if( NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release )
endif()
set( ELMA_SCREEN 320x240 )
include( ../../../port/game.cmake )
add_executable( bake $<TARGET_OBJECTS:game> bake.cpp null_platform.cpp
	${PORT}/console.cpp ${PORT}/compat.cpp )
target_include_directories( bake PRIVATE ${PORT}/shim )
target_compile_definitions( bake PRIVATE ${DEFS} )
target_compile_options( bake PRIVATE -std=gnu++17 ${FLAGS} )

# Comparison of the physics, see verify.sh:
add_executable( physhost physhost.cpp ../src/phys.cpp ../src/trig.cpp )
target_compile_definitions( physhost PRIVATE ELMA_GBA )
target_compile_options( physhost PRIVATE -std=gnu++17 ${FLAGS} )
foreach( T physorig physorig_sametrig )
	add_executable( ${T} $<TARGET_OBJECTS:game> physorig.cpp null_platform.cpp
		${PORT}/console.cpp ${PORT}/compat.cpp )
	target_include_directories( ${T} PRIVATE ${PORT}/shim )
	target_compile_definitions( ${T} PRIVATE ${DEFS} )
	target_compile_options( ${T} PRIVATE -std=gnu++17 ${FLAGS} )
endforeach()
target_sources( physorig_sametrig PRIVATE ../src/trig.cpp sametrig.cpp )
set_source_files_properties( sametrig.cpp PROPERTIES COMPILE_OPTIONS -fno-builtin )

# Saves of the batteryless version with imitated flash chips:
add_executable( flashtest flashtest.cpp ../src/save.cpp ../src/flash.cpp )
target_compile_definitions( flashtest PRIVATE ELMA_GBA BATTERYLESS FLASHSIM )
target_compile_options( flashtest PRIVATE -std=gnu++17 -w -fno-strict-aliasing )
