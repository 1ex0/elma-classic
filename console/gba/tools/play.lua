-- Plays a script in mGBA and takes screenshots:
-- Other commands: dump address, poke address=value, sound address (of Buffer),
-- memory from-to, film name (every third frame, 20 in a second, for
-- port/capture/gif.py).
--   ELMA_SCRIPT="60 A; 90 down RIGHT; 100 up RIGHT; 120 shot name; 130 quit" ELMA_SHOTS=folder
-- Numbers are frames. A key alone is a short press.
local bit = { A=1, B=2, SELECT=4, START=8, RIGHT=16, LEFT=32, UP=64, DOWN=128, R=256, L=512 }
local steps, keys, release, n, i = {}, 0, {}, 0, 1
for s in string.gmatch( os.getenv( "ELMA_SCRIPT" ), "[^;]+" ) do
	local t, c, a = string.match( s, "(%d+)%s+(%S+)%s*(%S*)" )
	table.insert( steps, { t=tonumber( t ), c=c, a=a } )
end
local rec, recaddr, film, filmed, filmstart
local dir = os.getenv( "ELMA_SHOTS" ) or "."
callbacks:add( "frame", function()
	n = n+1
	for k, t in pairs( release ) do
		if n >= t then keys = keys & ~k; release[k] = nil end
	end
	while steps[i] and n >= steps[i].t do
		local s = steps[i]
		if s.c == "quit" then os.exit( 0 )
		elseif s.c == "shot" then emu:screenshot( dir.."/"..s.a..".png" )
		elseif s.c == "film" then film = dir.."/"..s.a; filmed = 0; filmstart = n
		elseif s.c == "down" then keys = keys | bit[s.a]
		elseif s.c == "up" then keys = keys & ~bit[s.a]
		elseif s.c == "dump" then
			local f = io.open( dir.."/dump.txt", "a" )
			f:write( n, " ", string.format( "%08x", emu:read32( tonumber( s.a ) ) ), "\n" )
			f:close()
		elseif s.c == "sound" then rec = io.open( dir.."/sound.raw", "wb" ); recaddr = tonumber( s.a )
		elseif s.c == "memory" then -- memory from-to
			local a, b = string.match( s.a, "(%w+)-(%w+)" )
			local f = io.open( dir.."/memory.bin", "wb" )
			f:write( emu:readRange( tonumber( a ), tonumber( b )-tonumber( a ) ) )
			f:close()
		elseif s.c == "poke" then -- poke address=value, a byte
			local p, v = string.match( s.a, "(%w+)=(%w+)" )
			emu:write8( tonumber( p ), tonumber( v ) )
		else keys = keys | bit[s.c]; release[bit[s.c]] = n+4 end
		i = i+1
	end
	if film and (n-filmstart) % 3 == 0 then
		emu:screenshot( film..filmed..".png" )
		filmed = filmed+1
	end
	-- The two halves of the buffer of the mixer, 8 bit signed, 10512 Hz:
	if rec then rec:write( emu:readRange( recaddr+(n & 1)*176, 176 ) ); rec:flush() end
	emu:setKeys( keys )
end )
