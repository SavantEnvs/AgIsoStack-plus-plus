// Exercises the CAN identifier, ISO NAME and CANMessageData / CANMessage accessors with fuzzed
// contents and fuzzed indexes and lengths (bounds checks of get_data_custom_length, get_uint24, ...).
// Input: 4 bytes identifier, 8 bytes NAME, then the payload; the rest of the payload doubles as accessor arguments.
#include "isobus/isobus/can_identifier.hpp"
#include "isobus/isobus/can_message.hpp"
#include "isobus/isobus/can_message_data.hpp"
#include "isobus/isobus/can_NAME.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
	if (size < 12)
	{
		return -1;
	}
	std::uint32_t id;
	std::uint64_t nameRaw;
	std::memcpy(&id, data, 4);
	std::memcpy(&nameRaw, data + 4, 8);
	const std::uint8_t *payload = data + 12;
	const std::size_t payloadSize = size - 12;

	isobus::CANIdentifier identifier(id);
	(void)identifier.get_parameter_group_number();
	(void)identifier.get_destination_address();
	(void)identifier.get_source_address();
	(void)identifier.get_priority();
	(void)identifier.get_is_valid();

	isobus::NAME name(nameRaw);
	(void)name.get_full_name();
	(void)name.get_identity_number();
	(void)name.get_manufacturer_code();
	(void)name.get_function_code();

	isobus::CANMessage message(isobus::CANMessage::Type::Receive, identifier, payload, static_cast<std::uint32_t>(payloadSize), nullptr, nullptr, 0, 0);
	const std::uint32_t length = message.get_data_length();
	static const std::uint32_t bitLengths[] = { 0, 1, 7, 8, 13, 16, 24, 32, 33, 56, 64, 65 };
	const isobus::CANMessage::ByteFormat formats[] = { isobus::CANMessage::ByteFormat::LittleEndian, isobus::CANMessage::ByteFormat::BigEndian };
	for (std::uint32_t index = 0; index < length + 9; index++)
	{
		for (auto format : formats)
		{
			// The typed getters use vector::at(): reading past the end is signalled by an exception, so a
			// caller keeps index + width within get_data_length() (the same guard the stack's own parsers use).
			if ((index + 2) <= length)
			{
				(void)message.get_uint16_at(index, format);
				(void)message.get_int16_at(index, format);
			}
			if ((index + 3) <= length)
			{
				(void)message.get_uint24_at(index, format);
				(void)message.get_int24_at(index, format);
			}
			if ((index + 4) <= length)
			{
				(void)message.get_uint32_at(index, format);
				(void)message.get_int32_at(index, format);
			}
			if ((index + 8) <= length)
			{
				(void)message.get_uint64_at(index, format);
				(void)message.get_int64_at(index, format);
			}
			// Bit-field reads validate their own bounds and log instead of throwing
			for (auto bits : bitLengths)
			{
				(void)message.get_data_custom_length(index * 8 + (index % 8), bits, format);
				(void)message.get_data_custom_length(index, bits, format);
			}
		}
		if (index < length)
		{
			(void)message.get_uint8_at(index);
			(void)message.get_int8_at(index);
		}
		// get_bool_at() asserts bitIndex + length <= 8 and reads byte `index` with at()
		if (index < length)
		{
			for (std::uint8_t bit = 0; bit < 8; bit++)
			{
				for (std::uint8_t bitsWide = 1; bitsWide <= (8 - bit); bitsWide++)
				{
					(void)message.get_bool_at(index, bit, bitsWide);
				}
			}
		}
	}
	return 0;
}
