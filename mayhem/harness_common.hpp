// Shared helpers for the AgIsoStack++ fuzz harnesses: a deterministic time source, a loop-back
// "hardware" so the stack can transmit, and a decoder that turns fuzz bytes into CAN frames.
#ifndef MAYHEM_HARNESS_COMMON_HPP
#define MAYHEM_HARNESS_COMMON_HPP

#include "isobus/isobus/can_internal_control_function.hpp"
#include "isobus/isobus/can_message_frame.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/utility/time_source.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace fz
{
	/// Fully controlled clock: the stack only sees time that the harness advances.
	class FakeTime : public isobus::TimeSource
	{
	public:
		std::uint32_t get_current_time_ms() const override;
		std::uint64_t get_current_time_us() const override;
		void advance_ms(std::uint32_t ms);

	private:
		std::uint64_t now_us = 1000000;
	};

	extern FakeTime clock;

	/// One-time setup (installs the clock). Call from LLVMFuzzerInitialize.
	void init();

	/// Advances the clock in 10 ms steps, calling CANNetworkManager::update() after each step.
	void run_ms(std::uint32_t ms);

	/// Creates an internal control function and runs the address claim procedure to completion.
	std::shared_ptr<isobus::InternalControlFunction> claim_internal(std::uint64_t identity, std::uint8_t address);

	/// Makes an external node claim `address` on port 0 (so that partners and destinations resolve).
	void claim_external(std::uint64_t name, std::uint8_t address);

	/// Makes the NAME of an external control function with the given ISO NAME function code.
	std::uint64_t external_name(std::uint8_t functionCode, std::uint32_t identity);

	/// Creates a partner that matches `functionCode` and brings an external node with that function online at `address`.
	std::shared_ptr<isobus::PartneredControlFunction> make_partner(std::uint8_t functionCode, std::uint8_t address);

	/// Record layout, 13 bytes each: identifier (u32 LE; the low 29 bits are the CAN identifier, the top 3
	/// bits pick how long to run before the next frame), length selector (byte % 9), 8 data bytes.
	constexpr std::size_t FRAME_RECORD_SIZE = 13;

	/// Feeds every complete record to the network manager, running the stack between frames.
	void feed_frames(const std::uint8_t *data, std::size_t size);

	/// Deactivates every control function and lets the external ones time out, so the next input
	/// starts from an empty bus.
	void reset_network();
} // namespace fz

#endif
