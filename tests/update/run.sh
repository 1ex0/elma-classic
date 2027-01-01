#!/bin/bash
# Tests the updates of the consoles on this computer (macOS), with an own server:
#   tests/update/run.sh <folder of a built mbedTLS 2.28, with include and library>
set -e
M="$(cd "${1:?Usage: run.sh <mbedTLS>}" && pwd)"
LIB="$(dirname "$(find "$M" -name libmbedtls.a | head -1)")"
cd "$(dirname "$0")"
HERE="$(pwd)"
T="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$T"' EXIT
cd "$T"
head -c 700000 /dev/urandom > good.bin
openssl req -x509 -newkey rsa:2048 -nodes -keyout rootkey.pem -out root.pem -days 30 -subj "/CN=Test root" 2>/dev/null
openssl req -x509 -newkey rsa:2048 -nodes -keyout otherkey.pem -out other.pem -days 30 -subj "/CN=Other root" 2>/dev/null
openssl req -newkey rsa:2048 -nodes -keyout key.pem -out request.pem -subj "/CN=localhost" 2>/dev/null
sign() { # name, root, host, days
	echo "subjectAltName=DNS:$3" > ext
	openssl x509 -req -in request.pem -CA $2.pem -CAkey $2key.pem -CAcreateserial -days $4 -extfile ext -out $1.pem 2>/dev/null
}
sign good root localhost 30
sign foreign other localhost 30
sign wronghost root example.org 30
echo "subjectAltName=DNS:localhost" > ext
touch index; echo 01 > serial
printf '[ca]\ndefault_ca=d\n[d]\ndatabase=index\nserial=serial\nnew_certs_dir=.\ndefault_md=sha256\npolicy=p\n[p]\ncommonName=supplied\n' > ca.conf
openssl ca -batch -config ca.conf -cert root.pem -keyfile rootkey.pem -in request.pem -out expired.pem \
	-startdate 200101000000Z -enddate 210101000000Z -extfile ext -notext 2>/dev/null
run() { # port, certificate, case, what is wanted
	mkdir $1; cp good.bin $1/
	python3 -I "$HERE/server.py" "$T" $1 $2 $3 & local server=$!
	trap "kill $server 2>/dev/null" EXIT # It runs in a process of its own
	clang++ -std=gnu++17 -w -I"$M/include" -DUPDATE_LATEST="\"https://localhost:$1/latest\"" \
		-DUPDATE_FROM="\"https://localhost:$1/download/\"" -DPORT_VERSION='"1.00"' \
		"$HERE/test.cpp" "$HERE/../../port/update.cpp" cacert.o -L"$LIB" -lmbedtls -lmbedx509 -lmbedcrypto -o $1/test
	sleep 1
	echo "$3, certificate $2: $( cd $1 && ./test "$4" )" 
	local quiet=none
	case "$3 $4" in # The file is bad in some, which is seen only later
		*" new"|tampered*|longer*|cut*|http*|loop*) quiet=new ;;
	esac
	( cd $1 && ./test $quiet quiet ) && echo "$3, certificate $2: ok: in the background: $quiet"
	kill $server 2>/dev/null
}
cat > cacert.s <<X
.section __TEXT,__const
.globl _Cacert, _Cacertend
_Cacert:
.incbin "$T/root.pem"
.byte 0
_Cacertend:
.byte 0
X
clang -c cacert.s -o cacert.o
P=18443
while read -r cert case want; do
	P=$((P+1)); run $P $cert $case "$want" &
	[ $((P % 6)) != 0 ] || wait $(jobs -p)
done <<X
good new new
good spaces new
good chunked new
good same none
good older none
good norelease none
good busy busy
good nofile no file
good nodigest no file
good badurl no file
good badtag strange
good tampered damaged
good longer too long
good cut lost
good http secure
good loop redirections
foreign new not valid
wronghost new not valid
expired new date and time
X
wait $(jobs -p)
