cmake_minimum_required(VERSION 3.20)
project(AttendanceTracker VERSION 1.0.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime (/MT) — keeps the EXE self-contained, no VCRUNTIME DLLs needed.
# Must match the vcpkg triplet: x64-windows-static
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Dependencies supplied by vcpkg toolchain (pass -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
#   and -DVCPKG_TARGET_TRIPLET=x64-windows-static)
find_package(wxWidgets CONFIG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)
find_package(podofo CONFIG REQUIRED)
find_package(Xlnt CONFIG REQUIRED)

add_executable(AttendanceTracker WIN32
    main.cpp
    AppConfig.cpp
    AppConfig.h
    Database.cpp
    Database.h
    PasswordManager.cpp
    PasswordManager.h
    SmtpClient.cpp
    SmtpClient.h
    PdfReport.cpp
    PdfReport.h
    ExcelExport.cpp
    ExcelExport.h
    UISupport.cpp
    UISupport.h
    SplashScreen.cpp
    SplashScreen.h
    MainWindow.cpp
    MainWindow.h
    SetupTab.cpp
    SetupTab.h
    DemographicsTab.cpp
    DemographicsTab.h
    SessionsTab.cpp
    SessionsTab.h
    CertDateDialog.cpp
    CertDateDialog.h
    EmailDialog.cpp
    EmailDialog.h
    BackupRestoreDialog.cpp
    BackupRestoreDialog.h
    version.rc
)

# One or more vcpkg deps were built with debug CRT. For a release /MT build we only
# want LIBCMT + LIBCPMT. Exclude all four debug-CRT variants to avoid LNK2019 storms.
target_link_options(AttendanceTracker PRIVATE
    /NODEFAULTLIB:LIBCMTD       # debug static C runtime
    /NODEFAULTLIB:LIBCPMTD      # debug static C++ standard library
    /NODEFAULTLIB:MSVCRTD       # debug DLL C runtime
    /NODEFAULTLIB:MSVCPRTD      # debug DLL C++ standard library
)

target_link_libraries(AttendanceTracker PRIVATE
    wx::core
    wx::base
    unofficial::sqlite3::sqlite3
    podofo::podofo
    xlnt::xlnt
    ws2_32
    crypt32
)
