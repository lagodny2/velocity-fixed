#include <protection/patterns/define.hpp>
namespace patterns {
SIGNATURE(main_menu_panel, "client.dll:EC??488B05*????????488D15????????48");
SIGNATURE(csgo_hud_panel, "client.dll:488935*????????E8????????4885");
SIGNATURE (build_modern_weapon_skin, "client.dll:48 85 C9 0F 84 ? ? ? ? 48 8B C4 48 89 50 10");
SIGNATURE (create_base_type_cache, "client.dll:40 57 48 83 EC 20 4C 8B 49 18 44 8B D2 4C 63 41");
SIGNATURE (create_econ_item, "client.dll:48 83 EC ? B9 48 00 00 00 E8 ? ? ? ? 48 85 C0 74 ? 48 8D 0D");
SIGNATURE (econ_item_set_dynamic_attribute_value_uint, "client.dll:49 8B C0 48 8B CA 48 8B D0 4D 8B C1 >E9 ? ? ? ? CC CC CC CC CC CC CC CC CC CC CC CC CC CC CC 49 8B C0 48 8B CA 48 8B D0");
SIGNATURE (econ_item_view_set_attribute_value_by_name, "client.dll:40 53 48 83 EC ? 48 8B D9 48 81 C1 ? ? ? ? E8 ? ? ? ? 48 8B CB 48 83 C4");
SIGNATURE (econ_player_inventory_get_item_in_loadout, "client.dll:40 55 48 83 EC 30 49 63 E8");
SIGNATURE (equip_item_in_loadout, "client.dll:48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 89 54 24 10 57 41 54 41 55 41 56 41 57 48 83 EC 70");
SIGNATURE (get_attribute_definition_interface, "client.dll:85D278173B91500100007D0F488B81580100004863D2");
SIGNATURE (get_econ_item_schema, "client.dll:48 83 EC 28 E8 ? ? ? ? 48 8B 40 08 48 83 C4 28 C3");
SIGNATURE (get_resource_view, "rendersystemdx11.dll:48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 48 89 4C 24 ? 55 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 33 FF 4D 0F BE F8 89 7D ? 45 0F B6 E1 4C 8B 2D");
SIGNATURE (inventory_manager_get, "client.dll:>E8????????488BD8E8????????8B70");
SIGNATURE (so_cache_subscribed, "client.dll:4C 8B DC 55 56 41 56 49 8D 6B");
SIGNATURE (update_subclass, "client.dll:4C 8B DC 53 48 81 EC ? ? ? ? 48 8B 41");
}
