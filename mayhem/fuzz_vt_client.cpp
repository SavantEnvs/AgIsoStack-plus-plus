// Drives the network manager with a Virtual Terminal client partnered to a VT: VT status, object pool
// upload handshakes, version label responses, NACKs, command responses and auxiliary input messages.
// Input: a sequence of 13-byte CAN frame records (see harness_common.hpp).
#include "harness_common.hpp"

#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

using namespace isobus;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	fz::init();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	auto cf = fz::claim_internal(1, 0x1C);
	{
		// A small pool: a working set object (id 0), one data mask (1) and an output string (2)
		static const std::vector<std::uint8_t> pool = {
			0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
			0x01, 0x00, 0x03, 0x01, 0x00, 0x00, 0x00, 0x00
		};
		auto partner = fz::make_partner(static_cast<std::uint8_t>(NAME::Function::VirtualTerminal), 0x26);
		VirtualTerminalClient client(partner, cf);
		client.set_object_pool(0, &pool, "AgIso01");
		client.add_auxiliary_input_object_id(0x1000);
		client.initialize(false);
		fz::run_ms(100);
		client.update();
		fz::feed_frames(data, size);
		for (int i = 0; i < 10; i++)
		{
			fz::run_ms(50);
			client.update();
		}
		client.terminate();
	}
	fz::reset_network();
	return 0;
}
