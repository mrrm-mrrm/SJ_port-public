# [DR-1.0.1 #27] The module libraries of TA-1.0.1 §3, added in dependency order (AD-4, AD-25).
# Edges §3 leaves open (IP-1.0.1 Q-1): each engine module links host only until a later task
# needs an engine-to-engine edge; only app links host/win32.
set(SJPORT_ENGINE_MODULES
    engine/proc
    engine/files
    engine/content
    engine/mem
    engine/tick
    engine/input
    engine/draw
    engine/anim
    engine/text
    engine/gui
    engine/util
    engine/events
    engine/trace)

add_subdirectory(host)
if(WIN32)
    add_subdirectory(host/win32)
endif()
foreach(module IN LISTS SJPORT_ENGINE_MODULES)
    add_subdirectory(${module})
endforeach()
add_subdirectory(game/world)
add_subdirectory(persist)
add_subdirectory(audio)
add_subdirectory(game/shared)
add_subdirectory(game/title)
add_subdirectory(game/space)
add_subdirectory(game/deck)
add_subdirectory(app)
