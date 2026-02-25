# FindNatNet.cmake - Locate the OptiTrack NatNet SDK
#
# Setup instructions:
#   1. Download NatNet SDK from https://optitrack.com/software/natnet-sdk
#   2. Copy include/ files (NatNetTypes.h, NatNetCAPI.h, NatNetClient.h) to extern/natnet/include/
#   3. Copy lib/x64/NatNetLib.lib to extern/natnet/lib/
#   4. Copy lib/x64/NatNetLib.dll to extern/natnet/bin/

set(NATNET_ROOT "${CMAKE_SOURCE_DIR}/extern/natnet")

find_path(NatNet_INCLUDE_DIRS
    NAMES NatNetTypes.h NatNetCAPI.h NatNetClient.h
    PATHS "${NATNET_ROOT}/include"
    NO_DEFAULT_PATH
)

find_library(NatNet_LIBRARIES
    NAMES NatNetLib
    PATHS "${NATNET_ROOT}/lib"
    NO_DEFAULT_PATH
)

find_file(NatNet_DLL
    NAMES NatNetLib.dll
    PATHS "${NATNET_ROOT}/bin"
    NO_DEFAULT_PATH
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(NatNet
    REQUIRED_VARS NatNet_INCLUDE_DIRS NatNet_LIBRARIES NatNet_DLL
    FAIL_MESSAGE "NatNet SDK not found. Please follow the setup instructions in cmake/FindNatNet.cmake"
)

mark_as_advanced(NatNet_INCLUDE_DIRS NatNet_LIBRARIES NatNet_DLL)
