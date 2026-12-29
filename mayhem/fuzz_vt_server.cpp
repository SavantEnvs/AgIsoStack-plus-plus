// Drives the network manager with a Virtual Terminal server attached: address claim, PGN requests,
// TP/ETP reassembly, VT server command parsing, object pool transfer + parsing, version store/load.
// Input: a sequence of 13-byte CAN frame records (see harness_common.hpp).
#include "harness_common.hpp"

#include "isobus/isobus/isobus_virtual_terminal_server.hpp"

using namespace isobus;

class FuzzVTServer : public VirtualTerminalServer
{
public:
	explicit FuzzVTServer(std::shared_ptr<InternalControlFunction> cf) :
	  VirtualTerminalServer(cf) {}

	bool get_is_enough_memory(std::uint32_t requestedMemory) const override { return requestedMemory < 0x100000; }
	VTVersion get_version() const override { return VTVersion::Version6; }
	std::uint8_t get_number_of_navigation_soft_keys() const override { return 0; }
	std::uint8_t get_soft_key_descriptor_x_pixel_width() const override { return 60; }
	std::uint8_t get_soft_key_descriptor_y_pixel_height() const override { return 60; }
	std::uint8_t get_number_of_possible_virtual_soft_keys_in_soft_key_mask() const override { return 6; }
	std::uint8_t get_number_of_physical_soft_keys() const override { return 6; }
	std::uint16_t get_data_mask_area_size_x_pixels() const override { return 480; }
	std::uint16_t get_data_mask_area_size_y_pixels() const override { return 480; }
	void suspend_working_set(std::shared_ptr<VirtualTerminalServerManagedWorkingSet>, std::uint8_t, std::uint16_t, std::uint16_t, std::uint8_t) override {}
	SupportedWideCharsErrorCode get_supported_wide_chars(std::uint8_t, std::uint16_t, std::uint16_t, std::uint8_t &numberOfRanges, std::vector<std::uint8_t> &ranges) override
	{
		numberOfRanges = 0;
		ranges.clear();
		return static_cast<SupportedWideCharsErrorCode>(0);
	}
	std::vector<std::array<std::uint8_t, 7>> get_versions(NAME) override { return versions; }
	std::vector<std::array<std::uint8_t, 32>> get_extended_versions(NAME) override { return {}; }
	std::vector<std::uint8_t> get_supported_objects() const override { return { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48 }; }
	// A stored pool comes back as the version we saved, which is what a real VT does
	std::vector<std::uint8_t> load_version(const std::vector<std::uint8_t> &label, NAME) override
	{
		return (label.size() == 7 && stored.size() > 0) ? stored : std::vector<std::uint8_t>();
	}
	bool save_version(const std::vector<std::uint8_t> &pool, const std::vector<std::uint8_t> &label, NAME) override
	{
		stored = pool;
		if (label.size() == 7)
		{
			std::array<std::uint8_t, 7> entry;
			std::copy(label.begin(), label.end(), entry.begin());
			versions.push_back(entry);
		}
		return true;
	}
	bool delete_version(const std::vector<std::uint8_t> &, NAME) override { return true; }
	bool delete_all_versions(std::uint8_t, NAME) override { return true; }
	bool delete_object_pool(NAME) override { return true; }
	void handle_unexpected_working_set_shutdown(std::shared_ptr<VirtualTerminalServerManagedWorkingSet>, UnexpectedShutdownReason) override {}
	std::uint16_t abort_input(std::shared_ptr<VirtualTerminalServerManagedWorkingSet>) override { return 0xFFFF; }

private:
	std::vector<std::uint8_t> stored;
	std::vector<std::array<std::uint8_t, 7>> versions;
};

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	fz::init();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	auto cf = fz::claim_internal(1, 0x26);
	{
		FuzzVTServer server(cf);
		server.initialize();
		fz::feed_frames(data, size);
		fz::run_ms(500);
		server.join_parsing_threads();
	}
	fz::reset_network();
	return 0;
}
