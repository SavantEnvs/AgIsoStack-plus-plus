// Drives the network manager with a Task Controller client partnered to a TC: version/status
// handshake, structure/localization labels, DDOP upload, process data, language fallback.
// Input: a sequence of 13-byte CAN frame records (see harness_common.hpp).
#include "harness_common.hpp"

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"
#include "isobus/isobus/isobus_task_controller_client.hpp"

using namespace isobus;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	fz::init();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	auto cf = fz::claim_internal(1, 0x84);
	{
		auto ddop = std::make_shared<DeviceDescriptorObjectPool>(4);
		ddop->add_device("Fuzz", "1.0", "1", "FZ1.0", std::array<std::uint8_t, 7>{ 'e', 'n', 0x50, 0x00, 0x00, 0x00, 0xFF }, std::vector<std::uint8_t>(), 0);
		ddop->add_device_element("Dev", 0, 0, task_controller_object::DeviceElementObject::Type::Device, 1);
		ddop->add_device_process_data("State", 0x8F, NULL_OBJECT_ID, 1, 1, 2);
		auto partner = fz::make_partner(static_cast<std::uint8_t>(NAME::Function::TaskController), 0xF7);
		TaskControllerClient client(partner, cf, nullptr);
		client.configure(ddop, 1, 4, 1, true, true, true, true, true);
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
