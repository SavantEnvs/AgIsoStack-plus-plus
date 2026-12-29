// Fuzzes the Device Descriptor Object Pool (ISO 11783-10 DDOP) binary parser and everything that
// consumes a parsed pool: validation, ISOXML export and re-serialisation.
// Input: byte 0 selects the task controller version, the rest is the binary pool.
#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	if (size < 1)
	{
		return -1;
	}
	// Task controller versions 0..4 exist (TaskControllerServer::TaskControllerVersion); the constructor clamps the rest
	isobus::DeviceDescriptorObjectPool pool(data[0]);
	const bool parsed = pool.deserialize_binary_object_pool(data + 1, static_cast<std::uint32_t>(size - 1));

	std::uint16_t parentObject = 0;
	std::uint16_t faultyObject = 0;
	bool unknownReference = false;
	const bool valid = pool.validate(parentObject, faultyObject, unknownReference);

	std::string xml;
	pool.generate_task_data_iso_xml(xml, "fuzz", "1");
	pool.generate_device_iso_xml(xml, 1);

	std::vector<std::uint8_t> serialized;
	if (parsed && valid && pool.generate_binary_object_pool(serialized))
	{
		// A pool we wrote ourselves must read back
		isobus::DeviceDescriptorObjectPool again(data[0]);
		if (!again.deserialize_binary_object_pool(serialized))
		{
			__builtin_trap();
		}
	}
	return 0;
}
