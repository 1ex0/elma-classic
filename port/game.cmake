# The platform independent sources, shared by all ports.
set( PORT ${CMAKE_CURRENT_LIST_DIR} )
set( G ${PORT}/../src )
set( GAME ABC8 ADATOK ANIM BEALLIT BESTTIME CUSTOM DIALOG DIALOG32 DIGIT DISPLAY
	DOBOZ D_PIC ECSET EDITHELP EDITMENU EDITPLAY EDITTOLT EDITTOOL EDITUJ
	ED_CHECK FOGOCSKA GOLYKISZ GOLYOK GOLYUTK GYURU H_WAV JATEKOS KIRAJ320 KISKEP
	KOVETO KOZOS LEJATSZO LEPTET LGRFILE LOAD MAIN MAINMENU MENUKEP NEWUJ
	OPTIONS PEXTMENU PIC8 PICLIST PLAY QOPEN README RECORDER SKIP SPRITE STATE SZAKASZ
	TELJES TOPOL UPGRADE UTKOZES UTKOZES2 VALASZT2 VEKT2
	../desktop/F_WIN/W_K ../desktop/F_WIN/W_DI ../desktop/F_WIN/W_HHIGH )
list( TRANSFORM GAME PREPEND ${G}/ )
list( TRANSFORM GAME APPEND .CPP )


# PORT_VERSION comes from version.h:
file( STRINGS ${PORT}/version.h VERSIONLINE REGEX "define PORT_VERSION" )
string( REGEX MATCH "[0-9]+\\.[0-9]+" PORT_VERSION "${VERSIONLINE}" )
set_property( DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${PORT}/version.h )

add_library( game OBJECT ${GAME} )
target_include_directories( game PRIVATE ${PORT}/shim )
# ELMA_REGISTERED: match the elma.res of the full version
# ELMA_SCREEN: size of the picture, like 1280x720, see SCREEN.H
# PORT_BUILD: the version of the port on the title
set( DEFS ELMA_REGISTERED PORT_BUILD )
# PORT_UPDATE: the port can update itself, see update.h
if( PORT_UPDATE )
	list( APPEND DEFS PORT_UPDATE )
	enable_language( ASM )
	# elma_update_sources( target ): adds it to a program. Needs mbedTLS
	find_path( MBEDTLS_INCLUDE mbedtls/ssl.h REQUIRED )
	foreach( L mbedtls mbedx509 mbedcrypto )
		find_library( LIB_${L} ${L} REQUIRED )
	endforeach()
	function( elma_update_sources T )
		target_include_directories( ${T} PRIVATE ${MBEDTLS_INCLUDE} )
		target_link_libraries( ${T} ${LIB_mbedtls} ${LIB_mbedx509} ${LIB_mbedcrypto} )
		target_sources( ${T} PRIVATE ${PORT}/update.cpp ${PORT}/updatemenu.cpp ${PORT}/cacert.S )
		set_source_files_properties( ${PORT}/cacert.S PROPERTIES
			COMPILE_OPTIONS "-DCACERT=\"${PORT}/../third_party/cacert.pem\""
			OBJECT_DEPENDS ${PORT}/../third_party/cacert.pem )
	endfunction()
endif()
if( ELMA_SCREEN )
	string( REPLACE "x" ";" SIZE ${ELMA_SCREEN} )
	list( GET SIZE 0 SIZEX )
	list( GET SIZE 1 SIZEY )
	list( APPEND DEFS SCREENX=${SIZEX} SCREENY=${SIZEY} )
endif()
target_compile_definitions( game PRIVATE ${DEFS} )
# This code was written for Visual C++ 6: no strict aliasing, no fused
# multiply-add in the physics, signed char, string literals as char*.
set( FLAGS -fno-strict-aliasing -ffp-contract=off -fwrapv -fsigned-char -w )
target_compile_options( game PRIVATE -std=gnu++98 ${FLAGS}
	"SHELL:-include ${PORT}/shim/compat.h" )
