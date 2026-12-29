// Drives the network manager with the smaller protocol interfaces attached to one internal control
// function: diagnostics (DM messages), language command, time/date, maintain power, guidance,
// shortcut button and NMEA2000 (fast packet), plus the built-in heartbeat and PGN request protocol.
// Input: a sequence of 13-byte CAN frame records (see harness_common.hpp).
#include "harness_common.hpp"

#include "isobus/isobus/isobus_diagnostic_protocol.hpp"
#include "isobus/isobus/isobus_guidance_interface.hpp"
#include "isobus/isobus/isobus_language_command_interface.hpp"
#include "isobus/isobus/isobus_maintain_power_interface.hpp"
#include "isobus/isobus/isobus_shortcut_button_interface.hpp"
#include "isobus/isobus/isobus_time_date_interface.hpp"
#include "isobus/isobus/nmea2000_message_interface.hpp"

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
		DiagnosticProtocol diagnostics(cf);
		diagnostics.initialize();
		LanguageCommandInterface language(cf, true, true);
		language.initialize();
		TimeDateInterface timeDate(cf, [](TimeDateInterface::TimeAndDate &) { return false; });
		timeDate.initialize();
		MaintainPowerInterface maintainPower(cf);
		maintainPower.initialize();
		AgriculturalGuidanceInterface guidance(cf, nullptr);
		guidance.initialize();
		ShortcutButtonInterface shortcut(cf, true);
		shortcut.initialize();
		NMEA2000MessageInterface nmea(cf, false, false, false, false, false, false, false);
		nmea.initialize();

		fz::feed_frames(data, size);
		for (int i = 0; i < 10; i++)
		{
			fz::run_ms(50);
			diagnostics.update();
			maintainPower.update();
			guidance.update();
			shortcut.update();
			nmea.update();
		}
		nmea.terminate();
		diagnostics.terminate();
	}
	fz::reset_network();
	return 0;
}
