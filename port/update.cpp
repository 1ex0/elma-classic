// HTTPS with mbedTLS and the sockets of the console, see update.h. The certificates
// are checked with the roots in third_party/cacert.pem. TLS 1.2 is enough for GitHub.

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>
#include "console.h"
#include "update.h"
#include "version.h"

extern "C" const unsigned char Cacert[], Cacertend[]; // cacert.c, ends with 0

#define TIMEOUT 20000000000ull
#define MAXFILE (64*1024*1024)

static char Error[120];
static update_progress Progress;
static int Done, All;
static bool Stopped;
static cu64 Lastprogress, Lastdata;

const char* update_error( void ) { return Error; }

static bool fail( const char* text, int code = 0 ) {
	if( !Error[0] ) {
		if( code )
			snprintf( Error, sizeof( Error ), "%s (%d)", text, code );
		else
			snprintf( Error, sizeof( Error ), "%s", text );
	}
	return false;
}

// Keeps the screen alive. false: cancelled or nothing came for too long
static bool goon( void ) {
	cu64 now = con_nanosec();
	if( now-Lastprogress > 100000000ull ) {
		Lastprogress = now;
		if( Progress && !Progress( Done, All ) )
			Stopped = true;
	}
	if( Stopped )
		return fail( "Cancelled." );
	if( now-Lastdata > TIMEOUT )
		return fail( "The server does not answer." );
	return true;
}

// ---------------------------------------------------------------- Connection

struct connection {
	int fd;
	mbedtls_ssl_context ssl;
	mbedtls_ssl_config conf;
	unsigned char in[4096];
	int have, pos;
};

static mbedtls_x509_crt Roots;
static bool Rootsread = false;

static bool readroots( void ) {
	if( Rootsread )
		return true;
	mbedtls_x509_crt_init( &Roots );
	// More than 0 is the number of those it does not know, others are still good:
	if( mbedtls_x509_crt_parse( &Roots, Cacert, Cacertend-Cacert ) < 0 )
		return fail( "Bad certificates." );
	return Rootsread = true;
}

static bool waitsocket( int fd, bool write ) {
	for( ;; ) {
		if( !goon() )
			return false;
		fd_set s;
		FD_ZERO( &s );
		FD_SET( fd, &s );
		struct timeval t = { 0, 50000 };
		int n = select( fd+1, write ? NULL : &s, write ? &s : NULL, NULL, &t );
		if( n > 0 )
			return true;
		if( n < 0 && errno != EINTR )
			return fail( "Network error.", errno );
	}
}

static int sendsome( void* p, const unsigned char* d, size_t n ) {
	int r = send( ((connection*)p)->fd, d, n, 0 );
	if( r >= 0 )
		return r;
	return errno == EAGAIN || errno == EWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_NET_SEND_FAILED;
}

static int receivesome( void* p, unsigned char* d, size_t n ) {
	int r = recv( ((connection*)p)->fd, d, n, 0 );
	if( r >= 0 ) {
		Lastdata = con_nanosec();
		return r;
	}
	return errno == EAGAIN || errno == EWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_NET_RECV_FAILED;
}

static bool opensocket( connection* c, const char* host, const char* port ) {
	struct addrinfo hints, *list = NULL;
	memset( &hints, 0, sizeof( hints ) );
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	if( getaddrinfo( host, port, &hints, &list ) != 0 || !list )
		return fail( "GitHub was not found. Is the console online?" );
	int code = 0;
	for( struct addrinfo* a = list; a && c->fd < 0; a = a->ai_next ) {
		c->fd = socket( AF_INET, SOCK_STREAM, 0 );
		if( c->fd < 0 ) {
			code = errno;
			break;
		}
		fcntl( c->fd, F_SETFL, fcntl( c->fd, F_GETFL, 0 ) | O_NONBLOCK );
		int r = connect( c->fd, a->ai_addr, a->ai_addrlen );
		if( r < 0 && (errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EAGAIN) &&
				waitsocket( c->fd, true ) ) {
			#ifdef __3DS__
				// SO_ERROR is of no use on the real console (devkitPro's curl does not
				// ask for it either). If it is not connected, the handshake fails:
				r = 0;
			#else
				int e = 0;
				socklen_t size = sizeof( e );
				r = getsockopt( c->fd, SOL_SOCKET, SO_ERROR, &e, &size );
				if( r == 0 && e != 0 ) {
					errno = e;
					r = -1;
				}
			#endif
		}
		if( r < 0 ) {
			code = errno;
			close( c->fd );
			c->fd = -1;
		}
	}
	freeaddrinfo( list );
	return c->fd >= 0 || fail( "No connection to GitHub.", code );
}

// true: try again
static bool again( connection* c, int r ) {
	if( r == MBEDTLS_ERR_SSL_WANT_READ )
		return waitsocket( c->fd, false );
	if( r == MBEDTLS_ERR_SSL_WANT_WRITE )
		return waitsocket( c->fd, true );
	return false;
}

static void closeconnection( connection* c ) {
	mbedtls_ssl_free( &c->ssl );
	mbedtls_ssl_config_free( &c->conf );
	if( c->fd >= 0 )
		close( c->fd );
	delete c;
}

static connection* openconnection( std::string name ) {
	size_t colon = name.find( ':' );
	std::string port = colon == std::string::npos ? "443" : name.substr( colon+1 );
	name = name.substr( 0, colon );
	const char* host = name.c_str();
	connection* c = new connection;
	c->fd = -1;
	c->have = c->pos = 0;
	mbedtls_ssl_init( &c->ssl );
	mbedtls_ssl_config_init( &c->conf );
	Lastdata = con_nanosec();
	int r = 0;
	bool ok = readroots() && opensocket( c, host, port.c_str() );
	if( ok ) {
		ok = mbedtls_ssl_config_defaults( &c->conf, MBEDTLS_SSL_IS_CLIENT,
				MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT ) == 0;
		#if MBEDTLS_VERSION_NUMBER >= 0x03020000
			mbedtls_ssl_conf_min_tls_version( &c->conf, MBEDTLS_SSL_VERSION_TLS1_2 );
			mbedtls_ssl_conf_max_tls_version( &c->conf, MBEDTLS_SSL_VERSION_TLS1_2 );
		#else
			mbedtls_ssl_conf_min_version( &c->conf, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3 );
		#endif
		mbedtls_ssl_conf_authmode( &c->conf, MBEDTLS_SSL_VERIFY_REQUIRED );
		mbedtls_ssl_conf_ca_chain( &c->conf, &Roots, NULL );
		mbedtls_ssl_conf_rng( &c->conf, con_random, NULL );
		ok = ok && mbedtls_ssl_setup( &c->ssl, &c->conf ) == 0 &&
			mbedtls_ssl_set_hostname( &c->ssl, host ) == 0;
		if( !ok )
			fail( "No memory for the connection." );
	}
	if( ok ) {
		mbedtls_ssl_set_bio( &c->ssl, c, sendsome, receivesome, NULL );
		while( (r = mbedtls_ssl_handshake( &c->ssl )) != 0 && again( c, r ) )
			;
		if( r == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED ) {
			uint32_t why = mbedtls_ssl_get_verify_result( &c->ssl );
			ok = fail( why & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE) ?
				"Check the date and time of the console." : "The certificate of the server is not valid." );
		}
		else if( r != 0 )
			ok = fail( "No secure connection.", r );
	}
	if( !ok ) {
		closeconnection( c );
		return NULL;
	}
	return c;
}

static int readbyte( connection* c ) { // -1: end or error
	if( c->pos >= c->have ) {
		int r;
		if( !goon() )
			return -1;
		while( (r = mbedtls_ssl_read( &c->ssl, c->in, sizeof( c->in ) )) < 0 && again( c, r ) )
			;
		if( r <= 0 )
			return -1;
		c->have = r;
		c->pos = 0;
	}
	return c->in[c->pos++];
}

// ---------------------------------------------------------------- HTTP

typedef bool (*takedata)( void* p, const unsigned char* d, int n );

static bool readline( connection* c, std::string& line ) {
	line.clear();
	for( int b; (b = readbyte( c )) >= 0; ) {
		if( b == '\n' ) {
			if( !line.empty() && line[line.size()-1] == '\r' )
				line.erase( line.size()-1 );
			return true;
		}
		if( line.size() > 8000 )
			break;
		line += (char)b;
	}
	return fail( "The connection was lost." );
}

static bool readbody( connection* c, long size, takedata take, void* p ) { // -1: until the end
	while( size != 0 ) {
		int b = readbyte( c );
		if( b < 0 )
			return Error[0] == 0 && size < 0 ? true : fail( "The connection was lost." );
		c->pos--;
		int n = c->have-c->pos;
		if( size > 0 && n > size )
			n = (int)size;
		if( !take( p, c->in+c->pos, n ) )
			return false;
		c->pos += n;
		if( size > 0 )
			size -= n;
	}
	return true;
}

// Returns the status, 0: no answer. Follows redirections, only to https.
static int get( std::string url, takedata take, void* p ) {
	for( int jumps = 0; jumps < 5; jumps++ ) {
		if( url.compare( 0, 8, "https://" ) != 0 )
			return fail( "Not a secure address." );
		size_t slash = url.find( '/', 8 );
		std::string host = url.substr( 8, slash-8 ), path = slash == std::string::npos ? "/" : url.substr( slash );
		connection* c = openconnection( host );
		if( !c )
			return 0;
		std::string q = "GET "+path+" HTTP/1.1\r\nHost: "+host+"\r\nUser-Agent: elma-port/" PORT_VERSION
			"\r\nAccept: */*\r\nConnection: close\r\n\r\n";
		size_t sent = 0;
		while( sent < q.size() ) {
			int r = mbedtls_ssl_write( &c->ssl, (const unsigned char*)q.data()+sent, q.size()-sent );
			if( r > 0 )
				sent += r;
			else if( !again( c, r ) )
				break;
		}
		std::string line, location;
		int status = 0;
		long size = -1;
		bool chunks = false, ok = sent == q.size() ? readline( c, line ) : fail( "The connection was lost." );
		if( ok && sscanf( line.c_str(), "HTTP/%*s %d", &status ) != 1 )
			ok = fail( "A strange answer." );
		while( ok && (ok = readline( c, line )) && !line.empty() ) {
			size_t colon = line.find( ':' );
			if( colon == std::string::npos )
				continue;
			std::string name = line.substr( 0, colon ), value = line.substr( colon+1 );
			value.erase( 0, value.find_first_not_of( " \t" ) == std::string::npos ? value.size() : value.find_first_not_of( " \t" ) );
			if( !strcasecmp( name.c_str(), "location" ) )
				location = value;
			if( !strcasecmp( name.c_str(), "content-length" ) )
				size = strtol( value.c_str(), NULL, 10 );
			if( !strcasecmp( name.c_str(), "transfer-encoding" ) )
				chunks = !strcasecmp( value.c_str(), "chunked" );
		}
		bool jump = ok && status >= 300 && status < 400 && !location.empty();
		if( ok && !jump && status == 200 ) {
			if( chunks )
				for( ;; ) {
					if( !(ok = readline( c, line )) )
						break;
					size = strtol( line.c_str(), NULL, 16 );
					if( size <= 0 )
						break;
					if( !(ok = readbody( c, size, take, p ) && readline( c, line )) )
						break;
				}
			else
				ok = readbody( c, size, take, p );
		}
		closeconnection( c );
		if( !ok )
			return 0;
		if( !jump )
			return status;
		url = location[0] == '/' ? "https://"+host+location : location;
	}
	return fail( "Too many redirections." );
}

// ---------------------------------------------------------------- Releases

// The text after "key": from position at on, before end
static std::string value( const std::string& json, const char* key, size_t at, size_t end, size_t* where = NULL ) {
	std::string k = std::string( "\"" )+key+"\"";
	while( (at = json.find( k, at )) != std::string::npos && at < end ) {
		size_t i = at+k.size();
		while( i < json.size() && strchr( " \t\r\n", json[i] ) ) i++;
		if( i < json.size() && json[i] == ':' ) {
			i++;
			while( i < json.size() && strchr( " \t\r\n", json[i] ) ) i++;
			if( where )
				*where = at;
			size_t to = json[i] == '"' ? json.find( '"', i+1 ) : json.find_first_of( ",}\r\n", i );
			if( to == std::string::npos )
				break;
			return json[i] == '"' ? json.substr( i+1, to-i-1 ) : json.substr( i, to-i );
		}
		at = i;
	}
	return "";
}

static int numberof( const char* version ) {
	int a = 0, b = 0;
	if( sscanf( version, "%d.%d", &a, &b ) < 1 )
		return -1;
	return a*10000+b;
}

static bool taketext( void* p, const unsigned char* d, int n ) {
	std::string* s = (std::string*)p;
	if( s->size()+n > 1024*1024 )
		return fail( "A strange answer." );
	s->append( (const char*)d, n );
	return true;
}

static void begin( update_progress progress ) {
	Error[0] = 0;
	Progress = progress;
	Stopped = false;
	Done = All = 0;
	Lastprogress = 0;
}

int update_check( newrelease* r, const char* file, update_progress progress ) {
	begin( progress );
	std::string json;
	int status = get( UPDATE_LATEST, taketext, &json );
	if( status == 404 )
		return 0; // No release yet
	if( status != 200 ) {
		fail( status == 403 || status == 429 ? "GitHub is busy, try it again later." : "GitHub has no answer.", status );
		return -1;
	}
	std::string tag = value( json, "tag_name", 0, json.size() );
	if( tag.empty() || tag[0] != 'v' || numberof( tag.c_str()+1 ) < 0 || tag.size() > 12 ) {
		fail( "A strange answer." );
		return -1;
	}
	snprintf( r->version, sizeof( r->version ), "%s", tag.c_str()+1 );
	if( numberof( r->version ) <= numberof( PORT_VERSION ) )
		return 0;
	// The part of the list that is about this file:
	size_t at = json.find( "\"assets\"" ), next = 0;
	while( at != std::string::npos && at < json.size() ) {
		std::string name = value( json, "name", at, json.size(), &at );
		if( name.empty() )
			break;
		at++;
		if( name != file )
			continue;
		if( value( json, "name", at, json.size(), &next ).empty() )
			next = json.size();
		std::string url = value( json, "browser_download_url", at, next ), sum = value( json, "digest", at, next );
		r->size = atoi( value( json, "size", at, next ).c_str() );
		static const char from[] = UPDATE_FROM;
		if( url.compare( 0, sizeof( from )-1, from ) != 0 || url.size() >= sizeof( r->url ) ||
				sum.compare( 0, 7, "sha256:" ) != 0 || sum.size() != 71 || r->size <= 0 || r->size > MAXFILE )
			break;
		strcpy( r->url, url.c_str() );
		strcpy( r->sha256, sum.c_str()+7 );
		return 1;
	}
	fail( "The new version has no file for this console." );
	return -1;
}

bool con_replacefile( const char* now, const char* by ) {
	std::string old = std::string( now )+".old";
	remove( old.c_str() );
	if( rename( now, old.c_str() ) != 0 && access( now, F_OK ) == 0 )
		return false;
	if( rename( by, now ) != 0 ) {
		rename( old.c_str(), now );
		return false;
	}
	remove( old.c_str() );
	return true;
}

struct target { FILE* h; mbedtls_sha256_context sha; };

static bool takefile( void* p, const unsigned char* d, int n ) {
	target* t = (target*)p;
	if( Done+n > All )
		return fail( "The file is too long." );
	mbedtls_sha256_update( &t->sha, d, n );
	if( (int)fwrite( d, 1, n, t->h ) != n )
		return fail( "Writing failed. Is the card full?", errno );
	Done += n;
	return true;
}

bool update_download( const newrelease* r, const char* path, update_progress progress ) {
	begin( progress );
	All = r->size;
	target t;
	remove( path );
	t.h = fopen( path, "wb" );
	if( !t.h )
		return fail( "The folder of the game is read only.", errno );
	setvbuf( t.h, NULL, _IOFBF, 65536 );
	mbedtls_sha256_init( &t.sha );
	mbedtls_sha256_starts( &t.sha, 0 );
	int status = get( r->url, takefile, &t );
	unsigned char sum[32];
	char text[65];
	mbedtls_sha256_finish( &t.sha, sum );
	mbedtls_sha256_free( &t.sha );
	for( int i = 0; i < 32; i++ )
		sprintf( text+i*2, "%02x", sum[i] );
	bool ok = status == 200 || fail( "The file can not be downloaded.", status );
	if( fclose( t.h ) != 0 )
		ok = fail( "Writing failed. Is the card full?" );
	if( ok && (Done != All || strcmp( text, r->sha256 )) )
		ok = fail( "The file is damaged." );
	if( !ok )
		remove( path );
	return ok;
}

// ---------------------------------------------------------------- In the background

static newrelease Found;
static const char* Foundfile;
static bool Started = false;
static volatile int Running = 0, Have = 0, Cancel = 0;

static bool quiet( int, int ) {
	return !Cancel;
}

static void background( void ) {
	int have = !Cancel && con_netopen() && !Cancel && update_check( &Found, Foundfile, quiet ) > 0;
	con_netclose();
	__sync_synchronize();
	Have = have;
	__sync_synchronize();
	Running = 0;
}

void update_start( const char* file ) {
	Foundfile = file;
	Running = Started = true;
	if( !con_thread( background ) )
		Running = Started = false;
}

bool update_running( void ) { return Running != 0; }

const newrelease* update_found( void ) {
	if( Running || !Have )
		return NULL;
	__sync_synchronize();
	return &Found;
}

void update_cancel( void ) { Cancel = 1; }

void update_finish( void ) {
	Cancel = 1;
	if( Started )
		con_threadwait();
	Started = false;
}
