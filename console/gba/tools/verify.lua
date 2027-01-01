-- Waits for phystest.gba and writes its results, see verify.sh
local out = io.open( os.getenv( "ELMA_OUT" ), "w" )
callbacks:add( "frame", function()
	local base = 0x02030000
	if emu:read32( base ) < 54 then return end
	for i = 0, 53 do
		local r = base+4+54*8+i*24
		out:write( string.format( "%2d %08x steps %d apples %d deaths %d cycles %d\n", i+1, emu:read32( r ),
			emu:read32( r+4 ), emu:read32( r+8 ), emu:read32( r+12 ), emu:read32( base+4+i*4 ) ) )
	end
	out:close()
	os.exit( 0 )
end )
