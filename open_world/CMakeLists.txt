cmake_minimum_required(VERSION 3.16)

# Open-world domain packs: five independent targets, no cross-pack includes,
# no UIM dependency. UI + generic gameplay modules only (no streaming/terrain).
add_subdirectory(zcsr_open_world_quest)
add_subdirectory(zcsr_open_world_dialogue)
add_subdirectory(zcsr_open_world_inventory)
add_subdirectory(zcsr_open_world_party)
add_subdirectory(zcsr_open_world_interaction)

