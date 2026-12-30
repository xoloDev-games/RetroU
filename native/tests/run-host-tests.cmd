@echo off
setlocal
cd /d "%~dp0\..\.."
if not exist native\build mkdir native\build
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" > native\build\test-vs-env.log
if not "%errorlevel%"=="0" exit /b 1

rem Netplay tests: Fase 1.2-1.4 - formato, buffer y modulo
cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_format_test.cpp native\src\netplay_format.cpp native\src\netplay.cpp /Fo:native\build\ /Fe:native\build\netplay-format-test.exe > native\build\netplay-format-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-format-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_buffer_test.cpp native\src\netplay_buffer.cpp native\src\netplay_format.cpp native\src\netplay.cpp /Fo:native\build\ /Fe:native\build\netplay-buffer-test.exe > native\build\netplay-buffer-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-buffer-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_module_test.cpp native\src\netplay.cpp native\src\netplay_format.cpp native\src\netplay_buffer.cpp native\src\netplay_session.cpp native\src\netplay_desync.cpp /Fo:native\build\ /Fe:native\build\netplay-module-test.exe > native\build\netplay-module-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-module-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_transport_test.cpp native\src\netplay.cpp /Fo:native\build\ /Fe:native\build\netplay-transport-test.exe > native\build\netplay-transport-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-transport-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_delay_test.cpp native\src\netplay_delay.cpp /Fo:native\build\ /Fe:native\build\netplay-delay-test.exe > native\build\netplay-delay-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-delay-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_desync_test.cpp native\src\netplay_desync.cpp /Fo:native\build\ /Fe:native\build\netplay-desync-test.exe > native\build\netplay-desync-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-desync-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_desync_test.cpp native\src\netplay_desync.cpp /Fo:native\build\ /Fe:native\build\netplay-desync-test.exe > native\build\netplay-desync-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-desync-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_simulator_test.cpp native\src\netplay_simulator.cpp /Fo:native\build\ /Fe:native\build\netplay-simulator-test.exe > native\build\netplay-simulator-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-simulator-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /O2 /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_session_test.cpp native\src\netplay.cpp native\src\netplay_format.cpp native\src\netplay_buffer.cpp native\src\netplay_session.cpp native\src\netplay_delay.cpp native\src\netplay_desync.cpp /Fo:native\build\ /Fe:native\build\netplay-session-test.exe > native\build\netplay-session-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-session-test.exe
if not "%errorlevel%"=="0" exit /b 1

rem Netplay Fase 6: modelo aislado de sala multijugador FBNeo (6 slots).
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\netplay_room_test.cpp native\src\netplay_room.cpp /Fo:native\build\ /Fe:native\build\netplay-room-test.exe > native\build\netplay-room-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-room-test.exe
if not "%errorlevel%"=="0" exit /b 1

rem Netplay Fase 6: transporte TCP multi-peer (1 host + 5 guests).
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /I native\src native\tests\netplay_multi_transport_test.cpp native\src\netplay_multi_transport.cpp ws2_32.lib /Fo:native\build\ /Fe:native\build\netplay-multi-transport-test.exe > native\build\netplay-multi-transport-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-multi-transport-test.exe
if not "%errorlevel%"=="0" exit /b 1

rem Netplay Fase 5: UPnP/NAT-PMP y diagnostico de red.
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /I native\src native\tests\netplay_nat_test.cpp native\src\netplay_nat.cpp ws2_32.lib /Fo:native\build\ /Fe:native\build\netplay-nat-test.exe > native\build\netplay-nat-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-nat-test.exe
if not "%errorlevel%"=="0" exit /b 1

rem RetroNet: cliente C++/WUT (protocolo, STUN, capa fiable, rendezvous y sesiones).
set "RETRONET_SDKINC="
for /d %%D in ("C:\Program Files (x86)\Windows Kits\10\Include\10.*") do set "RETRONET_SDKINC=%%~fD"
set "RETRONET_SDKLIB="
for /d %%D in ("C:\Program Files (x86)\Windows Kits\10\Lib\10.*") do set "RETRONET_SDKLIB=%%~fD\um\x64"
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /I native\src /I "%RETRONET_SDKINC%\um" /I "%RETRONET_SDKINC%\shared" /I "%RETRONET_SDKINC%\winrt" native\tests\retronet_client_test.cpp native\src\netplay_retronet.cpp native\src\retronet\rn_protocol.cpp native\src\retronet\rn_net.cpp native\src\retronet\rn_stun.cpp native\src\retronet\rn_rendezvous.cpp native\src\retronet\rn_reliable.cpp native\src\retronet\rn_session.cpp /Fo:native\build\ /Fe:native\build\retronet-client-test.exe /link /LIBPATH:"%RETRONET_SDKLIB%" ws2_32.lib > native\build\retronet-client-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\retronet-client-test.exe
if not "%errorlevel%"=="0" exit /b 1

cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores native\tests\rom_settings_test.cpp native\src\rom_settings.cpp native\src\core_options.cpp native\src\msx_keyboard.cpp /Fo:native\build\ /Fe:native\build\rom-settings-native.exe > native\build\settings-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\rom-settings-native.exe native/build/settings-native-data
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /DRETROU_FBNEO /I native\tests\windows /I native\tests\support /I native\src /I native\build\generated native\tests\library_test.cpp native\src\gx2\retrou_data.cpp native\src\rom_paths.cpp native\src\rom_settings.cpp /Fo:native\build\ /Fe:native\build\library-test-native.exe > native\build\library-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\library-test-native.exe native/build/library-fixtures
if not "%errorlevel%"=="0" exit /b 1
"C:\Users\Lenovo\AppData\Local\Programs\Python\Python311\python.exe" native\tests\fbneo_catalog_test.py
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\image_loader_test.cpp native\src\gx2\gx2_image.cpp /Fo:native\build\ /Fe:native\build\image-loader-native.exe > native\build\image-loader-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\image-loader-native.exe native/build/image-loader-data
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\directory_mount_test.cpp /Fo:native\build\ /Fe:native\build\directory-mount-test.exe > native\build\directory-mount-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\directory-mount-test.exe native/build/virtual-sd-mount
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /FIhost_fs.hpp /I native\tests\support /I native\src native\tests\assets_test.cpp native\src\retrou_assets.cpp /Fo:native\build\ /Fe:native\build\assets-test.exe > native\build\assets-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\assets-test.exe native/build/assets-fixtures
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\frame_pixel_test.cpp /Fo:native\build\ /Fe:native\build\frame-pixel-test.exe > native\build\frame-pixel-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\frame-pixel-test.exe
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\fbneo_content_test.cpp /Fo:native\build\ /Fe:native\build\fbneo-content-test.exe > native\build\fbneo-content-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\fbneo-content-test.exe native/build/fbneo-content-fixtures
if not "%errorlevel%"=="0" exit /b 1
"C:\Users\Lenovo\AppData\Local\Programs\Python\Python311\python.exe" native\tests\pocket_zip_test.py
if not "%errorlevel%"=="0" exit /b 1
"C:\Users\Lenovo\AppData\Local\Programs\Python\Python311\python.exe" native\tests\prepare_bios_tests.py
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\tests /I native\src /I native\build\bios-test-deps /I native\build\bios-test-deps\include native\tests\netplay_identity_test.cpp native\src\netplay_identity.cpp native\src\netplay_profile.cpp native\src\netplay_persistence.cpp native\src\netplay_format.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c /Fo:native\build\ /Fe:native\build\netplay-identity-test.exe > native\build\netplay-identity-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-identity-test.exe native/build/netplay-identity-fixtures
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\tests /I native\src /I native\build\bios-test-deps /I native\build\bios-test-deps\include native\tests\netplay_persistence_test.cpp native\src\netplay_identity.cpp native\src\netplay_profile.cpp native\src\netplay_persistence.cpp native\src\netplay_format.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c /Fo:native\build\ /Fe:native\build\netplay-persistence-test.exe > native\build\netplay-persistence-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\netplay-persistence-test.exe native/build/netplay-persistence-fixtures
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\src /I native\tests /I native\build\bios-test-deps /I native\build\bios-test-deps\include /I .cores\mgba\src\third-party\zlib native\tests\bios_test.cpp native\src\retrou_bios.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c .cores\mgba\src\third-party\zlib\adler32.c .cores\mgba\src\third-party\zlib\crc32.c .cores\mgba\src\third-party\zlib\inflate.c .cores\mgba\src\third-party\zlib\inftrees.c .cores\mgba\src\third-party\zlib\inffast.c .cores\mgba\src\third-party\zlib\zutil.c /Fo:native\build\ /Fe:native\build\bios-test.exe > native\build\bios-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\bios-test.exe native/build/bios-fixtures

if not "%errorlevel%"=="0" exit /b 1
"C:\Users\Lenovo\AppData\Local\Programs\Python\Python311\python.exe" native\tests\prepare_updater_tests.py
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\tests\support /I native\src /I native\tests /I native\build\bios-test-deps /I native\build\bios-test-deps\include /I native\build\updater-test-deps /I .cores\mgba\src\third-party\zlib native\tests\updater_test.cpp native\src\updater.cpp native\src\updater_http.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c .cores\mgba\src\third-party\zlib\adler32.c .cores\mgba\src\third-party\zlib\crc32.c .cores\mgba\src\third-party\zlib\inflate.c .cores\mgba\src\third-party\zlib\inftrees.c .cores\mgba\src\third-party\zlib\inffast.c .cores\mgba\src\third-party\zlib\zutil.c /Fo:native\build\ /Fe:native\build\updater-test.exe > native\build\updater-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\updater-test.exe native/build/updater-fixtures-%RANDOM%-%RANDOM%
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\runtime_transition_test.cpp /Fo:native\build\ /Fe:native\build\runtime-transition-test.exe > native\build\runtime-transition-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\runtime-transition-test.exe

if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /I native\src native\tests\atari_family_test.cpp /Fo:native\build\ /Fe:native\build\atari-family-test.exe > native\build\atari-family-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\atari-family-test.exe
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /DRETROU_FBNEO /I native\tests\windows /I native\tests\support /I native\src /I native\build\generated native\tests\rom_names_test.cpp native\src\gx2\retrou_data.cpp native\src\rom_paths.cpp native\src\rom_settings.cpp /Fo:native\build\ /Fe:native\build\rom-names-test.exe > native\build\rom-names-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\rom-names-test.exe native/build/rom-name-fixtures
if not "%errorlevel%"=="0" exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\src /I native\tests /I native\build\bios-test-deps /I native\build\bios-test-deps\include native\tests\n64_migration_test.cpp native\src\n64\n64_migration.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c /Fo:native\build\ /Fe:native\build\n64-migration-test.exe > native\build\n64-migration-test-build.log 2>&1
if not "%errorlevel%"=="0" exit /b 1
native\build\n64-migration-test.exe native/build/n64-migration-fixtures-%RANDOM%-%RANDOM%
if errorlevel 1 exit /b 1
cl /nologo /std:c11 /FI"%~dp0support\vr4300_host_attributes.h" /I native\cores\retrou64\third_party\not64 /I native\cores\retrou64\platform\wiiu\shim native\tests\vr4300_exception_test.c native\cores\retrou64\third_party\not64\r4300\exception.c /Fo:native\build\ /Fe:native\build\vr4300-exception-test.exe > native\build\vr4300-exception-test-build.log 2>&1
if errorlevel 1 exit /b 1
native\build\vr4300-exception-test.exe
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\tests /I native\src /I native\build\bios-test-deps /I native\build\bios-test-deps\include native\tests\n64_cheats_test.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c /Fo:native\build\ /Fe:native\build\n64-cheats-test.exe > native\build\n64-cheats-host-build.log 2>&1
if errorlevel 1 exit /b 1
native\build\n64-cheats-test.exe native/build/n64-cheats-fixtures-%RANDOM%-%RANDOM%
if errorlevel 1 exit /b 1
rem Trucos Libretro (NES/SNES/GBA/MSX): parser cht, seleccion, catalogo y descarga simulada.
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DMBEDTLS_CONFIG_FILE=\"bios_mbedtls_config.h\" /I native\tests /I native\src /I native\build\bios-test-deps /I native\build\bios-test-deps\include native\tests\libretro_cheats_test.cpp native\src\rom_settings.cpp native\build\bios-test-deps\library\sha256.c native\build\bios-test-deps\library\platform_util.c /Fo:native\build\ /Fe:native\build\libretro-cheats-test.exe > native\build\libretro-cheats-tests-build.log 2>&1
if errorlevel 1 exit /b 1
native\build\libretro-cheats-test.exe native/build/libretro-cheats-fixtures-%RANDOM%-%RANDOM%
if errorlevel 1 exit /b 1
rem GBA-GB-1: sin RETROU_FBNEO, como el target retrou_gba_gx2.
cl /nologo /std:c++17 /EHsc /W4 /FIhost_fs.hpp /I native\tests\windows /I native\tests\support /I native\src native\tests\gba_gb_test.cpp native\src\gx2\retrou_data.cpp native\src\retrou_assets.cpp native\src\rom_paths.cpp native\src\rom_settings.cpp /Fo:native\build\ /Fe:native\build\gba-gb-test.exe > native\build\gba-gb-test-build.log 2>&1
if errorlevel 1 exit /b 1
native\build\gba-gb-test.exe native/build/gba-gb-fixtures
if errorlevel 1 exit /b 1

rem ROM-NORM-1: busqueda sin mayusculas, tildes ni signos.
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /I native\src native\tests\search_fold_test.cpp /Fo:native\build\ /Fe:native\build\search-fold-test.exe > native\build\search-fold-test-build.log 2>&1
if errorlevel 1 exit /b 1
native\build\search-fold-test.exe
if errorlevel 1 exit /b 1
