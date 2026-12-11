import unreal

MAP_PATH = "/Game/Maps/L_CityBlock_MVP"

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Create a clean, empty level. The city block itself is spawned at runtime by DWGameMode.
level_subsystem.new_level(MAP_PATH)

start = actor_subsystem.spawn_actor_from_class(
    unreal.PlayerStart,
    unreal.Vector(0.0, -1000.0, 200.0),
    unreal.Rotator(0.0, 90.0, 0.0),
)
if start:
    start.set_actor_label("PlayerStart_Bronx")

level_subsystem.save_current_level()
unreal.log("DrugWarsCity: created {}".format(MAP_PATH))
