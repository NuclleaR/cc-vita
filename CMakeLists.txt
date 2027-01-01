cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(cc_vita C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

# CC_NET: Wi-Fi and internet co-op, on by default (one app since 2026-10-23); OFF builds without it
option(CC_NET "Wi-Fi co-op" ON)
set(VITA_TITLEID  "CCRV00001")
set(VITA_VERSION  "00.02")

# LIVEAREA_DIR: LiveArea art (bubble icon, background, the picture on the system's start gate) made by
# tools/livearea/make_livearea.sh from your own game files. Such a VPK is for your own console only, and
# has the game's name. Without it the VPK has art of its own (tools/livearea/draw_cover.py) and a name
# that says what it is: that one may be given to others (tools/release/make_release.sh).
set(LIVEAREA_DIR "" CACHE PATH "folder with sce_sys/ LiveArea art")
if(LIVEAREA_DIR)
set(VITA_APP_NAME "Castle Crashers")
else()
set(VITA_APP_NAME "CC Vita (unofficial)")
endif()

# CC_BENCH: instead of the game an app beside it, that plays levels by itself and writes what they
# took to ux0:data/CastleCrashers/bench.txt (src/bench.h)
option(CC_BENCH "The benchmark instead of the game" OFF)
if(CC_BENCH)
set(VITA_APP_NAME "CC Bench")
set(VITA_TITLEID  "CCRV00002")
endif()

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall -std=gnu11")

include_directories(third_party/libtess2/Include)

set(APP_SOURCES src/main.c src/as_core.c src/as_mc.c src/as_lib.c src/as_render.c src/cc_host.c src/cc_native.c src/hostfont.c src/audio.c src/strtab.c src/language.c src/cc_buttons.c src/pause_menu.c src/help_book.c src/custom_char.c src/workshop_pak.c src/custom_animal.c src/paint_jr.c src/weapon_look.c src/fps.c src/bench.c)

add_executable(${PROJECT_NAME}
  ${APP_SOURCES}
  src/swf.c
  src/render.c
  src/cut_file.c
  src/picture_size.c
  third_party/libtess2/Source/bucketalloc.c
  third_party/libtess2/Source/dict.c
  third_party/libtess2/Source/geom.c
  third_party/libtess2/Source/mesh.c
  third_party/libtess2/Source/priorityq.c
  third_party/libtess2/Source/sweep.c
  third_party/libtess2/Source/tess.c
)

# see sce_gap.ld (needs CMake 3.13+ for target_link_options)
target_link_options(${PROJECT_NAME} PRIVATE "-Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/sce_gap.ld")
# which libraries really got in: tests/vpk_test.py looks for the license of each
target_link_options(${PROJECT_NAME} PRIVATE "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map")

target_link_libraries(${PROJECT_NAME}
  vita2d
  mpg123
  SceAudio_stub
  SceDisplay_stub
  SceGxm_stub
  SceSysmodule_stub
  SceCtrl_stub
  SceTouch_stub
  ScePgf_stub
  ScePvf_stub
  SceCommonDialog_stub
  SceAppMgr_stub
  SceAppUtil_stub
  ScePower_stub
  SceRtc_stub
  freetype
  png
  jpeg
  z
  m
  c
)

if(CC_BENCH)
target_compile_definitions(${PROJECT_NAME} PRIVATE CC_BENCH)
endif()

if(CC_NET)
target_sources(${PROJECT_NAME} PRIVATE src/net.c src/netplay.c src/upnp.c src/lobby.c)
target_compile_definitions(${PROJECT_NAME} PRIVATE CC_NET)
target_link_libraries(${PROJECT_NAME} SceNet_stub SceNetCtl_stub SceHttp_stub SceSsl_stub pthread)
endif()

# Vita trophies (need the NoTrpDrm plugin): an unsigned trophy pack and its NP communication id.
# TROPHY_ICONS=dir: your own ICON0.PNG / TROPnnn.PNG instead of the drawn ones.
# Set up like Rinnegatamante's own NoTrpDrm ports (World of Goo): unsafe self, plain
# SceNpTrophy stub, and NO NP_COMMUNICATION_ID in param.sfo (with it the 2026-10-20 builds
# failed to start: "Could not prepare the application to start").
option(CC_TROPHIES "Vita trophies through NoTrpDrm (experimental)" OFF)
set(TROPHY_ICONS "" CACHE PATH "folder with trophy icons")
if(CC_TROPHIES)
target_sources(${PROJECT_NAME} PRIVATE src/trophies.c)
target_compile_definitions(${PROJECT_NAME} PRIVATE CC_TROPHIES)
target_link_libraries(${PROJECT_NAME} SceNpTrophy_stub)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/TROPHY.TRP
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_trp.py ${CMAKE_CURRENT_BINARY_DIR}/TROPHY.TRP ${TROPHY_ICONS}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_trp.py)
set(TROPHY_FILES FILE ${CMAKE_CURRENT_BINARY_DIR}/TROPHY.TRP sce_sys/trophy/CCRV00001_00/TROPHY.TRP)
endif()

# The LiveArea art: LIVEAREA_DIR's (see above), or our own
if(LIVEAREA_DIR)
set(ART ${LIVEAREA_DIR})
else()
set(ART ${CMAKE_CURRENT_BINARY_DIR}/cover)
add_custom_command(
  OUTPUT ${ART}/sce_sys/icon0.png ${ART}/sce_sys/livearea/contents/bg.png ${ART}/sce_sys/livearea/contents/startup.png
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/livearea/draw_cover.py ${ART}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/livearea/draw_cover.py)
endif()
set(LIVEAREA_FILES
  FILE ${ART}/sce_sys/icon0.png sce_sys/icon0.png
  FILE ${ART}/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE ${ART}/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)

# The licenses of what is in the program. LICENSES_DIR: the texts that come with the libraries' sources
# (tools/release/sources.py fetches them); a VPK without them may not be given to others.
set(LICENSES_DIR "" CACHE PATH "folder with the libraries' licenses")
set(LICENSE_FILES
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/licenses/README.txt licenses/README.txt
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE licenses/cc-vita.txt
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/libtess2/LICENSE.txt licenses/libtess2.txt)
if(LICENSES_DIR)
file(GLOB LICENSE_TEXTS ${LICENSES_DIR}/*.txt)
foreach(text ${LICENSE_TEXTS})
  get_filename_component(name ${text} NAME)
  list(APPEND LICENSE_FILES FILE ${text} licenses/${name})
endforeach()
endif()

# The Ukrainian texts (data/text) and the letters the game's font lacks, drawn from data/font/uk.txt:
# both go in the VPK, no file of the game's is in them
set(LETTERS ${CMAKE_CURRENT_BINARY_DIR}/letters.bin)
add_custom_command(OUTPUT ${LETTERS}
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/draw_letters.py ${CMAKE_CURRENT_SOURCE_DIR}/data/font/uk.txt ${LETTERS}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/draw_letters.py ${CMAKE_CURRENT_SOURCE_DIR}/data/font/uk.txt)
set(TEXT_FILES
  FILE ${LETTERS} letters.bin
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/data/text/uk.txt text/uk.txt
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/data/text/uk_vita.txt text/uk_vita.txt)

# Wi-Fi hosting binds ports, which a "safe" homebrew may not (sceNetBind gives EACCES)
if(CC_NET)
vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME} UNSAFE)
else()
vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME})
endif()
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  ${TEXT_FILES}
  ${TROPHY_FILES}
  ${LIVEAREA_FILES}
  ${LICENSE_FILES}
)
