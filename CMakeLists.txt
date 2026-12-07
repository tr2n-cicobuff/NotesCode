cmake_minimum_required(VERSION 3.21)

project(NotesCode VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_standard_project_setup()

qt_add_executable(NotesCode
    src/main.cpp
    src/app/MainWindow.h
    src/app/MainWindow.cpp
    src/app/Settings.h
    src/app/Settings.cpp
    src/app/Theme.h
    src/app/Theme.cpp
    src/vault/Vault.h
    src/vault/Vault.cpp
    src/vault/FileTree.h
    src/vault/FileTree.cpp
    src/editor/TextEditor.h
    src/editor/TextEditor.cpp
    src/editor/Highlighter.h
    src/editor/Highlighter.cpp
    src/editor/FindBar.h
    src/editor/FindBar.cpp
    src/editor/EditorTabs.h
    src/editor/EditorTabs.cpp
    src/run/RunPlan.h
    src/run/RunPlan.cpp
    src/run/Tools.h
    src/run/Tools.cpp
    src/run/Runner.h
    src/run/Runner.cpp
    src/run/OutputPanel.h
    src/run/OutputPanel.cpp
    src/tasks/TaskList.h
    src/tasks/TaskList.cpp
)

target_include_directories(NotesCode PRIVATE src)

target_link_libraries(NotesCode PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(NotesCode PRIVATE /utf-8)
endif()

set_target_properties(NotesCode PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)
