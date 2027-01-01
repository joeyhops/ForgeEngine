add_executable(game
  src/main.cpp
  src/stb_impl.cpp
  src/ForgeGame.cpp
  src/PlayerEntity.cpp
  src/EnemyEntity.cpp
  src/InputManager.cpp
  src/PlayerControllerSystem.cpp
  src/PlayerMotorSystem.cpp
  src/GameFlowSystem.cpp
  src/GameSystems.cpp
)

forge_link_engine(game)
forge_enable_warnings(game)
target_compile_definitions(game PRIVATE SHOW_HITBOX_TRAILS)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            PROPERTY VS_STARTUP_PROJECT game)
if (UNIX)
  set_target_properties(game PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
  )
endif()

