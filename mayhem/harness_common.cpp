#include "harness_common.hpp"

#include "isobus/isobus/can_hardware_abstraction.hpp"
#include "isobus/isobus/can_NAME.hpp"
#include "isobus/utility/system_timing.hpp"

#include <vector>

namespace isobus
{
	// The stack's hardware abstraction: no real bus, every transmitted frame is looped back to the
	// network manager as a "transmitted" frame, as the real hardware interface does.
	bool send_can_message_frame_to_hardware(const CANMessageFrame &frame)
	{
		on_transmit_can_message_frame_from_hardware(frame);
		return true;
	}
} // namespace isobus

namespace fz
{
	FakeTime clock;

	std::uint32_t FakeTime::get_current_time_ms() const
	{
		return static_cast<std::uint32_t>(now_us / 1000U);
	}

	std::uint64_t FakeTime::get_current_time_us() const
	{
		return now_us;
	}

	void FakeTime::advance_ms(std::uint32_t ms)
	{
		now_us += static_cast<std::uint64_t>(ms) * 1000U;
	}

	void init()
	{
		isobus::SystemTiming::override_time_source(&clock);
		isobus::CANNetworkManager::CANNetwork.initialize();
	}

	void run_ms(std::uint32_t ms)
	{
		for (std::uint32_t elapsed = 0; elapsed < ms; elapsed += 10)
		{
			clock.advance_ms(10);
			isobus::CANNetworkManager::CANNetwork.update();
		}
	}

	std::shared_ptr<isobus::InternalControlFunction> claim_internal(std::uint64_t identity, std::uint8_t address)
	{
		isobus::NAME name(0);
		name.set_arbitrary_address_capable(true);
		name.set_industry_group(2);
		name.set_device_class(0);
		name.set_function_code(128);
		name.set_manufacturer_code(1407);
		name.set_identity_number(static_cast<std::uint32_t>(identity & 0x1FFFFF));
		auto cf = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0, address);
		// Address claiming takes a random delay of up to 153 ms plus the 250 ms contention wait
		for (int i = 0; (i < 100) && !cf->get_address_valid(); i++)
		{
			run_ms(50);
		}
		for (int i = 0; (i < 100) && cf->is_in_post_claim_quiet_period(); i++)
		{
			run_ms(10);
		}
		return cf;
	}

	static isobus::CANMessageFrame make_frame(std::uint32_t identifier, std::uint8_t length, const std::uint8_t *data)
	{
		isobus::CANMessageFrame frame = {};
		frame.timestamp_us = clock.get_current_time_us();
		frame.identifier = identifier & 0x1FFFFFFFU;
		frame.channel = 0;
		frame.dataLength = length;
		frame.isExtendedFrame = true;
		for (std::uint8_t i = 0; i < length; i++)
		{
			frame.data[i] = data[i];
		}
		return frame;
	}

	void claim_external(std::uint64_t name, std::uint8_t address)
	{
		std::uint8_t data[8];
		for (int i = 0; i < 8; i++)
		{
			data[i] = static_cast<std::uint8_t>(name >> (8 * i));
		}
		isobus::CANNetworkManager::CANNetwork.process_receive_can_message_frame(make_frame(0x18EEFF00U | address, 8, data));
		run_ms(10);
	}

	std::uint64_t external_name(std::uint8_t functionCode, std::uint32_t identity)
	{
		isobus::NAME name(0);
		name.set_arbitrary_address_capable(true);
		name.set_industry_group(2);
		name.set_device_class(0);
		name.set_function_code(functionCode);
		name.set_manufacturer_code(1407);
		name.set_identity_number(identity & 0x1FFFFF);
		return name.get_full_name();
	}

	std::shared_ptr<isobus::PartneredControlFunction> make_partner(std::uint8_t functionCode, std::uint8_t address)
	{
		std::vector<isobus::NAMEFilter> filters{ isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, functionCode) };
		auto partner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, filters);
		claim_external(external_name(functionCode, 0x777), address);
		return partner;
	}

	void feed_frames(const std::uint8_t *data, std::size_t size)
	{
		static const std::uint32_t delaysMs[8] = { 0, 1, 5, 20, 50, 250, 1250, 1500 };
		for (std::size_t offset = 0; (offset + FRAME_RECORD_SIZE) <= size; offset += FRAME_RECORD_SIZE)
		{
			const std::uint8_t *record = data + offset;
			std::uint32_t identifier = static_cast<std::uint32_t>(record[0]) |
			  (static_cast<std::uint32_t>(record[1]) << 8) |
			  (static_cast<std::uint32_t>(record[2]) << 16) |
			  (static_cast<std::uint32_t>(record[3]) << 24);
			std::uint8_t length = static_cast<std::uint8_t>(record[4] % 9);
			isobus::CANNetworkManager::CANNetwork.process_receive_can_message_frame(make_frame(identifier, length, record + 5));
			run_ms(delaysMs[identifier >> 29]);
			if (0 == (identifier >> 29))
			{
				isobus::CANNetworkManager::CANNetwork.update();
			}
		}
	}

	void reset_network()
	{
		auto &network = isobus::CANNetworkManager::CANNetwork;
		for (const auto &partner : network.get_partnered_control_functions())
		{
			network.deactivate_control_function(partner);
		}
		for (const auto &internal : network.get_internal_control_functions())
		{
			network.deactivate_control_function(internal);
		}
		// External control functions go offline after two unanswered requests for address claim
		for (int round = 0; round < 3; round++)
		{
			std::uint8_t request[3] = { 0x00, 0xEE, 0x00 };
			network.process_receive_can_message_frame(make_frame(0x18EAFFFEU, 3, request));
			run_ms(1500);
		}
	}
} // namespace fz
