cmake_minimum_required(VERSION 3.21)
project(hack-trax VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# vcpkg dependencies
find_package(imgui CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)

# NatNet SDK (user-supplied in extern/natnet/)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
find_package(NatNet REQUIRED)

add_executable(hack-trax WIN32
    src/main.cpp
    src/app/Application.cpp
    src/app/Config.cpp
    src/natnet/NatNetReceiver.cpp
    src/natnet/MocapFrame.cpp
    src/rttrpm/RTTrPMSender.cpp
    src/rttrpm/RTTrPMPacket.cpp
    src/rttrpm/ByteBuffer.cpp
    src/transform/CoordinateTransform.cpp
    src/gui/GuiManager.cpp
    src/gui/PanelConnection.cpp
    src/gui/PanelRigidBodies.cpp
    src/gui/PanelOutput.cpp
    src/gui/PanelLog.cpp
    src/gui/PanelSimulator.cpp
    src/gui/PanelStats.cpp
    src/gui/Panel3DView.cpp
    src/simulator/Simulator.cpp
    src/app.rc
)

# Enable async exception handling for NatNet wrapper so try/catch can catch access violations
set_source_files_properties(src/natnet/NatNetReceiver.cpp PROPERTIES COMPILE_FLAGS "/EHa")

target_compile_definitions(hack-trax PRIVATE NATNETLIB_IMPORTS)

target_include_directories(hack-trax PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${NatNet_INCLUDE_DIRS}
)

target_link_libraries(hack-trax PRIVATE
    ${NatNet_LIBRARIES}
    imgui::imgui
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    d3d11.lib
    dxgi.lib
    d3dcompiler.lib
    ws2_32.lib
    winmm.lib
)

# Copy NatNetLib.dll to output directory
add_custom_command(TARGET hack-trax POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${NatNet_DLL}" "$<TARGET_FILE_DIR:hack-trax>"
)
