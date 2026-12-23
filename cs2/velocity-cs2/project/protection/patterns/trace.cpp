// Trace manager, rays, filters, bullet penetration.
// Edit a signature here; only this file recompiles. Syntax: see protection/patterns/define.hpp.
#include <protection/patterns/define.hpp>

namespace patterns {

	SIGNATURE (game_trace_manager,         "client.dll:488B0D*????????488D3452~");
	SIGNATURE (trace_ray,                  "client.dll:488954241048894C240855535657415441564157488DAC24????????B8");
	SIGNATURE (trace_ray_entity,                      "client.dll:4C8BDC49895B0849896B1049897318574881EC????????33C00F57C0660F7F4424?498BF8");
	SIGNATURE (trace_hull,                 "client.dll:>E8????????440F2F6D4C");
	SIGNATURE (trace_filter_init,          "client.dll:48895C24??48897424??574883EC??0FB641??33FF24");
	SIGNATURE (trace_filter_set_collision, "client.dll:000041B800010000>E8????????4C397F38");
	SIGNATURE (trace_bullet,               "client.dll:40535741564883EC508B8424");
	SIGNATURE (trace_bullet_data_init,     "client.dll:48895C24??48896C24??48897424??57415641574883EC??????????4D8D71");
	SIGNATURE (trace_bullet_update,        "client.dll:48895C24??48896C24??48897424??574881EC????????488BE90F297424??488BCA498BF9");
	SIGNATURE (trace_bullet_free,                     "client.dll:4055415541574883EC");

} // namespace patterns
