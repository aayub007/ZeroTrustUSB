# Integrated firmware backup

main.cpp is the full integrated firmware saved before the display-only test.
platformio.ini is the configuration saved at the same time. No secrets were copied.

To restore the integrated firmware later: copy this main.cpp to src/main.cpp, restore this platformio.ini, set default_envs to esp32-s3-devkitc-1, and use build_src_filter = +<*> -<display_only.cpp> in that environment. The remaining integrated source/header/dashboard/audio files are still in place.
