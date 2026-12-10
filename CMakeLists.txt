cmake_minimum_required(VERSION 3.21)

project(NotesCode VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

qt_standard_project_setup()

qt_add_executable(NotesCode
    src/main.cpp
    src/app/MainWindow.h
    src/app/MainWindow.cpp
    src/app/Platform.h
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
    src/editor/ExtraKeysBar.h
    src/editor/ExtraKeysBar.cpp
    src/run/RunPlan.h
    src/run/RunPlan.cpp
    src/run/Tools.h
    src/run/Tools.cpp
    src/run/RunnerBase.h
    src/run/Runner.h
    src/run/Runner.cpp
    src/run/RemoteRunner.h
    src/run/RemoteRunner.cpp
    src/run/TermuxDialog.h
    src/run/TermuxDialog.cpp
    src/run/OutputPanel.h
    src/run/OutputPanel.cpp
    src/sync/SyncPlan.h
    src/sync/SyncPlan.cpp
    src/sync/GitHubClient.h
    src/sync/GitHubClient.cpp
    src/sync/SyncEngine.h
    src/sync/SyncEngine.cpp
    src/sync/SyncDialog.h
    src/sync/SyncDialog.cpp
    src/tasks/TaskList.h
    src/tasks/TaskList.cpp
)

qt_add_resources(NotesCode termux
    PREFIX "/termux"
    BASE termux
    FILES termux/notescode-runner.py
)

target_include_directories(NotesCode PRIVATE src)

target_link_libraries(NotesCode PRIVATE Qt6::Widgets Qt6::Network)

if(MSVC)
    target_compile_options(NotesCode PRIVATE /utf-8)
endif()

if(ANDROID)
    include(FetchContent)
    FetchContent_Declare(
        android_openssl
        DOWNLOAD_EXTRACT_TIMESTAMP true
        URL https://github.com/KDAB/android_openssl/archive/refs/heads/master.zip
    )
    FetchContent_MakeAvailable(android_openssl)
    include(${android_openssl_SOURCE_DIR}/android_openssl.cmake)
    add_android_openssl_libraries(NotesCode)

    set_target_properties(NotesCode PROPERTIES
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE 1
    )
endif()

set_target_properties(NotesCode PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)
