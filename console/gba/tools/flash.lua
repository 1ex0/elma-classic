-- An imitated flash chip for the batteryless ROM in mGBA (0.11 or later). Use it
-- together with play.lua, and with a ROM filled up to 16 MB with 0xff:
--   ELMA_CHIP=swapped|amd|intel
-- It writes ELMA_SHOTS/flash.txt, and at the end flash.bin: the last 256 KB.
local kind = os.getenv( "ELMA_CHIP" ) or "swapped"
local dir = os.getenv( "ELMA_SHOTS" ) or "."
local rom = emu.memory.cart0
local log = io.open( dir.."/flash.txt", "w" )
local w0, w1 = rom:read16( 0 ), rom:read16( 2 )
local step, last, erased, programmed, bad, frame = 0, 0, 0, 0, 0, 0
local hidden
local function say( ... ) log:write( frame, " ", string.format( ... ), "\n" ); log:flush() end
local function number( on )
	rom:write16( 0, on and 1 or w0 ); rom:write16( 2, on and 0x227e or w1 )
end
local function erase( at )
	at = at & ~0x1ffff
	if at < 0xfc0000 then bad = bad+1; say( "erases the game at %x", at ); return end
	for i = 0, 0xfffe, 2 do rom:write16( at+i, 0xffff ) end
	erased = erased+1; say( "erased %x", at )
end
local function program( at, v )
	if at < 0xfc0000 or rom:read16( at ) & v ~= v then bad = bad+1; say( "bad write at %x", at ); return end
	rom:write16( at, v ); programmed = programmed+1
end
emu:setRangeWatchpoint( function( w )
	local at, v = w.address & 0xffffff, w.newValue & 0xffff
	-- The ROM can not be read now:
	if emu:readRegister( "pc" ) >> 24 ~= 2 or emu:read16( 0x04000208 ) & 1 ~= 0 or emu:read16( 0x040000c6 ) & 0x8000 ~= 0 then
		bad = bad+1; say( "the game uses the ROM during a command, pc %x", emu:readRegister( "pc" ) )
	end
	if kind == "intel" then
		-- Until 0xff it shows its status, 0x80 is ready:
		if step == 1 then step = 0; program( at, v ); hidden = { at, rom:read16( at ) }; rom:write16( at, 0x80 )
		elseif last == 0x20 and v == 0xd0 then erase( at ); hidden = { at, 0xffff }; rom:write16( at, 0x80 )
		elseif v == 0xff then
			number( false )
			if hidden then rom:write16( hidden[1], hidden[2] ); hidden = nil end
		elseif v == 0x90 then number( true )
		elseif v == 0x40 then step = 1 end
		last = step == 1 and 0x40 or v
		return
	end
	local c = v
	if kind == "swapped" then c = v & 0xfffc | (v & 1) << 1 | v >> 1 & 1 end
	if step == 3 then step = 0; program( at, v )
	elseif c == 0xf0 then step = 0; number( false )
	elseif (step == 0 or step == 4) and at == 0xaaa and c == 0xaa then step = step+1
	elseif (step == 1 or step == 5) and at == 0x554 and c == 0x55 then step = step+1
	elseif step == 2 and at == 0xaaa and c == 0xa0 then step = 3
	elseif step == 2 and at == 0xaaa and c == 0x80 then step = 4
	elseif step == 2 and at == 0xaaa and c == 0x90 then step = 0; number( true )
	elseif step == 6 and c == 0x30 then step = 0; erase( at )
	else step = 0 end
end, 0x08000000, 0x09000000, C.WATCHPOINT_TYPE.WRITE )
local quit = os.exit
os.exit = function( ... )
	say( "%d erased, %d programmed, %d errors", erased, programmed, bad )
	local f = io.open( dir.."/flash.bin", "wb" )
	for i = 0xfc0000, 0xffffff, 0x10000 do f:write( rom:readRange( i, 0x10000 ) ) end
	f:close(); quit( ... )
end
callbacks:add( "frame", function() frame = frame+1 end )
emu:reset() -- The game may have looked for the chip already
