// Looks for a newer release of the ports on GitHub, and downloads it. Only the
// network is here, updatemenu.cpp has the screens.
#ifndef PORT_UPDATE_H
#define PORT_UPDATE_H

#include <stdint.h>

#define UPDATE_REPOSITORY "1ex0/elma-classic"
#ifndef UPDATE_LATEST // tests/update has its own server
#define UPDATE_LATEST "https://api.github.com/repos/" UPDATE_REPOSITORY "/releases/latest"
#define UPDATE_FROM "https://github.com/" UPDATE_REPOSITORY "/releases/download/"
#endif

struct newrelease {
	char version[16];
	char url[400];
	char sha256[65];
	int size;
};

// Called about ten times in a second. false: stop
typedef bool (*update_progress)( int done, int all );

// 1: there is a newer one, 0: there is not, -1: failed, see update_error
int update_check( newrelease* r, const char* file, update_progress progress );
// Downloads to path and compares size and SHA-256. The file is deleted if it is not right:
bool update_download( const newrelease* r, const char* path, update_progress progress );
const char* update_error( void );

// The quiet check at the start, in a thread of its own. Nobody hears of failures.
// While it runs, the functions above must not be used.
void update_start( const char* file );
bool update_running( void );
const newrelease* update_found( void );        // NULL: nothing new, or not known yet
void update_cancel( void );                    // Does not wait
void update_finish( void );                    // Cancels and waits, before the exit

// What a console has to provide:
bool con_netopen( void );                      // false: no network
void con_netclose( void );
int con_random( void*, unsigned char* out, size_t size ); // Good enough for keys, 0: done
bool con_thread( void (*run)( void ) );        // Starts it with a low priority. false: failed
void con_threadwait( void );                   // Until it has ended
extern const char* const con_updatefile;       // Name of the file in the release
const char* con_updatepath( void );            // Where to download it
bool con_install( void );                      // Puts it in the place of this program
bool con_replacefile( const char* now, const char* by ); // For con_install. The old one comes back if it fails
bool con_restart( void );                      // The new one starts after the exit. false: it can not

#endif
