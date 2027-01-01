# PlayStation Vita build, see README.md. Needs VitaSDK.
cmake_minimum_required( VERSION 3.20 )
if( NOT DEFINED CMAKE_TOOLCHAIN_FILE )
	set( CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" )
endif()
project( elma C CXX ASM )
include( "${VITASDK}/share/vita.cmake" REQUIRED )
if( NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release )
endif()

set( ELMA_SCREEN 960x544 ) # native
set( PORT_UPDATE ON )
include( ../../port/game.cmake )

# elma_test: scripted input and screenshots, see port/console_test.h
foreach( T elma elma_test )
	add_executable( ${T} $<TARGET_OBJECTS:game> platform_vita.cpp
		${PORT}/console.cpp ${PORT}/compat.cpp )
	target_include_directories( ${T} PRIVATE ${PORT}/shim )
	target_compile_definitions( ${T} PRIVATE ${DEFS} )
	target_compile_options( ${T} PRIVATE -std=gnu++17 ${FLAGS} )
	elma_update_sources( ${T} )
	target_link_libraries( ${T} SceAppMgr_stub SceNet_stub SceNetCtl_stub
		SceLibKernel_stub SceAppUtil_stub SceAudio_stub SceCommonDialog_stub
		SceCtrl_stub SceDisplay_stub SceGxm_stub ScePower_stub SceSysmodule_stub
		SceTouch_stub m stdc++ pthread )
	# UNSAFE: to write to the folder of the program when it updates itself
	vita_create_self( ${T}.self ${T} UNSAFE )
endforeach()
target_compile_definitions( elma_test PRIVATE ELMA_TESTHOOK TITLEID="ELMA00002" )

if( PORT_VERSION MATCHES "^[0-9][.]" ) # It wants two digits
	set( VITAVERSION 0${PORT_VERSION} )
else()
	set( VITAVERSION ${PORT_VERSION} )
endif()
vita_create_vpk( elma.vpk ELMA00001 elma.self VERSION ${VITAVERSION} NAME "Elasto Mania"
	FILE ${CMAKE_CURRENT_SOURCE_DIR}/icon0.png sce_sys/icon0.png )
vita_create_vpk( elma_test.vpk ELMA00002 elma_test.self VERSION ${VITAVERSION} NAME "Elma test" )
