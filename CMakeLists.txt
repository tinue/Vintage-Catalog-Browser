# Vintage Catalog Browser: Qt 6 Widgets.
#
#   cmake -B build -G Ninja && cmake --build build
#   ctest --test-dir build
cmake_minimum_required(VERSION 3.21)
set(CMAKE_OSX_DEPLOYMENT_TARGET "15.8" CACHE STRING "Minimum macOS version")
# The version; ReleaseIt (release.yaml) reads and raises it here
set(APP_VERSION "0.9.0")
project(VintageCatalogBrowser VERSION ${APP_VERSION} LANGUAGES CXX)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Svg: for the plugin that reads SVG pictures in instructions. macdeployqt packs it only if the app links the module.
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Svg Test)
# Shows a manual inside the window. Without it, it only opens in the system's viewer.
find_package(Qt6 QUIET OPTIONAL_COMPONENTS PdfWidgets)
qt_standard_project_setup()

# ── What needs no window ──────────────────────────────────────────────────
add_library(catalog STATIC
  src/Catalog.cpp   src/Catalog.hpp    # the file, read
  src/CatalogFile.cpp src/CatalogFile.hpp  # its text and values, read and saved together
  src/Edits.cpp     src/Edits.hpp      # changes, written into the file
  src/Format.cpp    src/Format.hpp     # the keys and values of a catalog
  src/Filter.cpp    src/Filter.hpp     # which programs are shown
  src/Listing.cpp   src/Listing.hpp    # a BASIC listing
  src/Marks.cpp     src/Marks.hpp      # the owner's marks, and how they are written
  src/Paths.cpp     src/Paths.hpp      # a path as the user sees it
  src/Preset.cpp    src/Preset.hpp     # what the emulator is given
  src/Product.hpp                      # the emulators
  src/Settings.cpp  src/Settings.hpp   # what this computer remembers
  src/SourceFile.cpp src/SourceFile.hpp  # what a program is loaded from
  src/TextFile.cpp  src/TextFile.hpp)  # a listing or instructions, edited
target_include_directories(catalog PUBLIC src)
target_link_libraries(catalog PUBLIC Qt6::Core)

add_executable(catalog-tool tools/catalog-tool.cpp)
target_link_libraries(catalog-tool PRIVATE catalog)

# ── The application, as a library the tests use too ───────────────────────
add_library(browser STATIC
  src/Theme.cpp        src/Theme.hpp         # colours, fonts, style sheet
  src/Pictures.cpp     src/Pictures.hpp      # displays in their colours, and prints
  src/Widgets.cpp      src/Widgets.hpp       # the design's own parts
  src/Text.hpp                               # words that several parts need
  src/Markdown.cpp     src/Markdown.hpp      # instructions
  src/FilterPanel.cpp  src/FilterPanel.hpp   # the column at the left
  src/ProgramList.cpp  src/ProgramList.hpp   # the list, and the wall of displays
  src/SourceView.cpp   src/SourceView.hpp    # the listing
  src/ManualView.cpp   src/ManualView.hpp    # the documents
  src/Form.cpp         src/Form.hpp          # a program, edited: what all forms have
  src/FormParts.cpp    src/FormParts.hpp     # and are made of
  src/FormAbout.cpp    src/FormText.cpp      src/FormLink.cpp  src/FormManual.cpp  src/FormSetup.cpp
  src/Page.cpp         src/Page.hpp          # the tabs of a program
  src/DetailPanel.cpp  src/DetailPanel.hpp   # one program, and Launch
  src/Emulator.hpp                           # Calc-U-1600 and Calc-U-59
  src/AboutDialog.cpp  src/AboutDialog.hpp   # the version
  src/Links.hpp                              # the project on the web
  src/MainWindow.cpp   src/MainWindow.hpp)
# The commit, looked up at each build
add_custom_target(build_id
  COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR} -DVERSION=${APP_VERSION}
          -DHEADER=${CMAKE_CURRENT_BINARY_DIR}/generated/BuildId.h -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/build-id.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildId.h
  COMMENT "Build ID" VERBATIM)
add_dependencies(browser build_id)
target_include_directories(browser PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_definitions(browser PUBLIC APP_VERSION="${APP_VERSION}")
target_link_libraries(browser PUBLIC catalog Qt6::Widgets Qt6::Svg)
if(APPLE)
  target_sources(browser PRIVATE src/Emulator.mm)
  set_source_files_properties(src/Emulator.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(browser PUBLIC "-framework AppKit")
else()
  target_sources(browser PRIVATE src/EmulatorStub.cpp)
endif()
if(TARGET Qt6::PdfWidgets)
  target_link_libraries(browser PUBLIC Qt6::PdfWidgets)
  target_compile_definitions(browser PRIVATE HAVE_PDF)
endif()
if(NOT MSVC)
  target_compile_options(catalog PRIVATE -Wall -Wextra)
  target_compile_options(browser PRIVATE -Wall -Wextra)
endif()
file(GLOB fonts RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS fonts/*.ttf)
qt_add_resources(browser fonts PREFIX / FILES ${fonts})
# The window's icon (macOS takes the bundle's)
qt_add_resources(browser icon PREFIX / BASE packaging/linux FILES packaging/linux/vintage-catalog-browser.png)

qt_add_executable(Vintage-Catalog-Browser MACOSX_BUNDLE WIN32 src/main.cpp)
target_link_libraries(Vintage-Catalog-Browser PRIVATE browser)
set_target_properties(Vintage-Catalog-Browser PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
  MACOSX_BUNDLE_ICON_FILE AppIcon
  MACOSX_BUNDLE_COPYRIGHT "Copyright (C) 2026 Martin Erzberger"
  MACOSX_BUNDLE_BUNDLE_NAME "Vintage Catalog Browser"
  MACOSX_BUNDLE_GUI_IDENTIFIER ch.erzberger.vintage-catalog-browser
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
if(APPLE)
  # Made by packaging/make-icons.sh
  set(icons ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/AppIcon.icns ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Assets.car)
  target_sources(Vintage-Catalog-Browser PRIVATE ${icons})
  set_source_files_properties(${icons} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

# ── Tests ─────────────────────────────────────────────────────────────────
enable_testing()
qt_add_executable(CatalogTest tests/CatalogTest.cpp tests/Fixture.hpp)
target_link_libraries(CatalogTest PRIVATE catalog Qt6::Gui Qt6::Test)
target_compile_definitions(CatalogTest PRIVATE SCHEMA="${CMAKE_CURRENT_SOURCE_DIR}/docs/program-catalog/catalog.schema.json")
qt_add_executable(WindowTest tests/WindowTest.cpp tests/Fixture.hpp)
target_link_libraries(WindowTest PRIVATE browser Qt6::Test)
foreach(t CatalogTest WindowTest)
  add_test(NAME ${t} COMMAND ${t})
  set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/tests/screen.json;QT_STYLE_OVERRIDE=macos")
endforeach()
