// Drives the network manager with a Task Controller server attached: client address claim, version and
// status requests, DDOP transfer over TP/ETP, process data commands, technical capabilities.
// Input: a sequence of 13-byte CAN frame records (see harness_common.hpp).
#include "harness_common.hpp"

#include "isobus/isobus/isobus_task_controller_server.hpp"

using namespace isobus;

class FuzzTCServer : public TaskControllerServer
{
public:
	FuzzTCServer(std::shared_ptr<InternalControlFunction> cf, const TaskControllerOptions &options) :
	  TaskControllerServer(cf, 2, 255, 16, options) {}

	bool activate_object_pool(std::shared_ptr<ControlFunction>, ObjectPoolActivationError &, ObjectPoolErrorCodes &, std::uint16_t &, std::uint16_t &) override { return true; }
	bool change_designator(std::shared_ptr<ControlFunction>, std::uint16_t, const std::vector<std::uint8_t> &) override { return true; }
	bool deactivate_object_pool(std::shared_ptr<ControlFunction>) override { return true; }
	bool delete_device_descriptor_object_pool(std::shared_ptr<ControlFunction>, ObjectPoolDeletionErrors &) override { return true; }
	bool get_is_stored_device_descriptor_object_pool_by_structure_label(std::shared_ptr<ControlFunction>, const std::vector<std::uint8_t> &, const std::vector<std::uint8_t> &) override { return false; }
	bool get_is_stored_device_descriptor_object_pool_by_localization_label(std::shared_ptr<ControlFunction>, const std::array<std::uint8_t, 7> &) override { return false; }
	bool get_is_enough_memory_available(std::uint32_t bytes) override { return bytes < 0x100000; }
	void identify_task_controller(std::uint8_t) override {}
	void on_client_timeout(std::shared_ptr<ControlFunction>) override {}
	void on_process_data_acknowledge(std::shared_ptr<ControlFunction>, std::uint16_t, std::uint16_t, std::uint8_t, ProcessDataCommands) override {}
	void on_client_version_received(std::shared_ptr<ControlFunction>, std::uint8_t) override {}
	bool on_value_command(std::shared_ptr<ControlFunction>, std::uint16_t, std::uint16_t, std::int32_t, std::uint8_t &) override { return true; }
	bool store_device_descriptor_object_pool(std::shared_ptr<ControlFunction>, const std::vector<std::uint8_t> &, bool) override { return true; }
};

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	fz::init();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	auto cf = fz::claim_internal(1, 0xF7);
	{
		FuzzTCServer server(cf, TaskControllerOptions().with_documentation().with_implement_section_control().with_tc_geo_without_position_based_control().with_tc_geo_with_position_based_control().with_peer_control_assignment());
		server.initialize();
		fz::feed_frames(data, size);
		fz::run_ms(500);
		server.terminate();
	}
	fz::reset_network();
	return 0;
}
