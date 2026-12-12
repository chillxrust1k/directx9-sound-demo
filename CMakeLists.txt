cmake_minimum_required(VERSION 3.10)
project(directx9_sound_demo CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Одна и та же сцена Direct3D 9, два звуковых API
add_executable(demo_directsound WIN32 directsound/main.cpp)
target_link_libraries(demo_directsound PRIVATE d3d9 dsound dxguid winmm)

add_executable(demo_xaudio2 WIN32 xaudio2/main.cpp)
target_link_libraries(demo_xaudio2 PRIVATE d3d9 xaudio2 dxguid winmm ole32)

# Программы ищут звуки в папке sounds/ рядом с exe
foreach(target demo_directsound demo_xaudio2)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/sounds" "$<TARGET_FILE_DIR:${target}>/sounds")
endforeach()
