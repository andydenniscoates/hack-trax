#include "natnet/NatNetReceiver.h"
#include <NatNetCAPI.h>
#include <spdlog/spdlog.h>

// NOTE: This file is compiled with /EHa so try/catch(...) catches access violations

static void NATNET_CALLCONV natnetLogCallback(Verbosity level, const char* szMessage) {
    switch (level) {
    case Verbosity_Error:   spdlog::error("[NatNet SDK] {}", szMessage); break;
    case Verbosity_Warning: spdlog::warn("[NatNet SDK] {}", szMessage); break;
    case Verbosity_Info:    spdlog::info("[NatNet SDK] {}", szMessage); break;
    case Verbosity_Debug:   spdlog::debug("[NatNet SDK] {}", szMessage); break;
    default:                spdlog::info("[NatNet SDK] {}", szMessage); break;
    }
}

NatNetReceiver::NatNetReceiver(FrameBuffer& frameBuffer)
    : m_frameBuffer(frameBuffer)
    , m_lastFpsCalc(std::chrono::steady_clock::now())
{
    // Enable NatNet SDK logging
    NatNet_SetLogCallback(natnetLogCallback);

    // Log SDK version
    unsigned char ver[4] = {};
    NatNet_GetVersion(ver);
    spdlog::info("NatNet SDK version: {}.{}.{}.{}", ver[0], ver[1], ver[2], ver[3]);
}

NatNetReceiver::~NatNetReceiver() {
    disconnect();
}

bool NatNetReceiver::connect(const NatNetConfig& config) {
    if (m_connected.load()) {
        spdlog::warn("Already connected to Motive");
        return false;
    }

    m_config = config;

    try {
        spdlog::info("Creating NatNetClient...");
        m_client = new NatNetClient();
        spdlog::info("NatNetClient created OK");

        // Set connection parameters
        sNatNetClientConnectParams connectParams;
        memset(&connectParams, 0, sizeof(connectParams));
        connectParams.serverAddress = m_config.serverAddress.c_str();
        connectParams.localAddress = m_config.localAddress.c_str();
        connectParams.connectionType = (m_config.connectionType == 0)
            ? ConnectionType_Multicast
            : ConnectionType_Unicast;

        spdlog::info("Connecting to {} (local: {}, mode: {})...",
                     m_config.serverAddress, m_config.localAddress,
                     m_config.connectionType == 0 ? "Multicast" : "Unicast");

        // Set frame callback
        m_client->SetFrameReceivedCallback(dataCallback, this);
        spdlog::info("Frame callback set");

        // Connect
        ErrorCode result = m_client->Connect(connectParams);
        spdlog::info("Connect returned: {}", static_cast<int>(result));

        if (result != ErrorCode_OK) {
            spdlog::error("Failed to connect to Motive at {}: error code {}",
                          m_config.serverAddress, static_cast<int>(result));
            delete m_client;
            m_client = nullptr;
            return false;
        }
    }
    catch (...) {
        spdlog::error("NatNet SDK crashed during connect - is Motive running?");
        m_client = nullptr;
        return false;
    }

    m_connected.store(true);
    m_framesReceived.store(0);
    m_fpsCounter = 0;
    m_lastFpsCalc = std::chrono::steady_clock::now();

    spdlog::info("Connected to Motive at {} ({})",
                 m_config.serverAddress,
                 m_config.connectionType == 0 ? "Multicast" : "Unicast");

    // Query rigid body names
    refreshDataDescriptions();

    return true;
}

void NatNetReceiver::disconnect() {
    if (!m_connected.load()) return;

    if (m_client) {
        m_client->Disconnect();
        delete m_client;
        m_client = nullptr;
    }

    m_connected.store(false);
    m_rigidBodyNames.clear();

    spdlog::info("Disconnected from Motive");
}

void NatNetReceiver::refreshDataDescriptions() {
    if (!m_client) return;

    sDataDescriptions* pDescriptions = nullptr;
    ErrorCode result = m_client->GetDataDescriptionList(&pDescriptions);
    if (result != ErrorCode_OK || !pDescriptions) {
        spdlog::warn("Failed to get data descriptions from Motive");
        return;
    }

    m_rigidBodyNames.clear();

    for (int i = 0; i < pDescriptions->nDataDescriptions; i++) {
        if (pDescriptions->arrDataDescriptions[i].type == Descriptor_RigidBody) {
            sRigidBodyDescription* pRB =
                pDescriptions->arrDataDescriptions[i].Data.RigidBodyDescription;
            if (pRB) {
                m_rigidBodyNames[pRB->ID] = pRB->szName;
                spdlog::info("Found rigid body: {} (ID: {})", pRB->szName, pRB->ID);
            }
        }
    }

    spdlog::info("Loaded {} rigid body descriptions", m_rigidBodyNames.size());
}

void NATNET_CALLCONV NatNetReceiver::dataCallback(
    sFrameOfMocapData* pFrameData, void* pUserData)
{
    auto* receiver = static_cast<NatNetReceiver*>(pUserData);
    if (!receiver || !pFrameData) return;

    try {
        receiver->processFrame(pFrameData);
    } catch (...) {
        spdlog::error("Exception in frame callback - possible header/ABI mismatch");
    }
}

void NatNetReceiver::processFrame(sFrameOfMocapData* pData) {
    MocapFrame frame;
    frame.frameNumber = static_cast<uint32_t>(pData->iFrame);
    frame.timestamp = pData->fTimestamp;

    // Calculate latency
    if (m_client) {
        double latencySec = m_client->SecondsSinceHostTimestamp(
            pData->CameraMidExposureTimestamp);
        frame.latencyMs = static_cast<float>(latencySec * 1000.0);
    }

    // Sanity check rigid body count (guard against struct layout mismatch)
    int nRB = pData->nRigidBodies;
    if (nRB < 0 || nRB > MAX_RIGIDBODIES) {
        static bool warned = false;
        if (!warned) {
            spdlog::error("Invalid nRigidBodies={} - possible NatNet header mismatch!", nRB);
            warned = true;
        }
        return;
    }

    // Convert rigid bodies
    for (int i = 0; i < nRB; i++) {
        const sRigidBodyData& src = pData->RigidBodies[i];

        RigidBodyData rb;
        rb.id = src.ID;
        rb.position = {src.x, src.y, src.z};
        rb.orientation = {src.qx, src.qy, src.qz, src.qw};
        rb.meanError = src.MeanError;
        rb.trackingValid = (src.params & 0x01) != 0;

        // Look up name
        auto it = m_rigidBodyNames.find(src.ID);
        if (it != m_rigidBodyNames.end()) {
            rb.name = it->second;
        } else {
            rb.name = "RigidBody_" + std::to_string(src.ID);
        }

        frame.rigidBodies.push_back(std::move(rb));
    }

    // Extract labeled markers (individual LEDs / active markers)
    int nMarkers = pData->nLabeledMarkers;
    if (nMarkers < 0 || nMarkers > MAX_LABELED_MARKERS) {
        static bool markerWarned = false;
        if (!markerWarned) {
            spdlog::error("Invalid nLabeledMarkers={}", nMarkers);
            markerWarned = true;
        }
    } else {
        for (int i = 0; i < nMarkers; i++) {
            const sMarker& src = pData->LabeledMarkers[i];

            LabeledMarkerData lm;
            lm.id = src.ID;
            lm.position = {
                static_cast<double>(src.x),
                static_cast<double>(src.y),
                static_cast<double>(src.z)
            };
            lm.size = src.size;
            lm.residual = src.residual;
            lm.occluded = (src.params & 0x01) != 0;
            lm.active = (src.params & 0x20) != 0;
            lm.trackingValid = !lm.occluded;

            frame.labeledMarkers.push_back(std::move(lm));
        }
    }

    // Route labeled markers:
    //  - Rigid body members (entityID != 0) → attach as TrackedMarkerData on parent rb
    //  - Standalone points (entityID == 0)   → promote to full RigidBodyData so they
    //    stream in the same trackable format as the simulator (centroid + orientation +
    //    tracked point), matching what disguise expects for BlackTrax beacons.
    {
        std::vector<LabeledMarkerData> remaining;
        for (const auto& lm : frame.labeledMarkers) {
            int entityID = 0, memberID = 0;
            NatNet_DecodeID(lm.id, &entityID, &memberID);

            if (entityID != 0) {
                // This marker belongs to a rigid body — attach as TrackedMarkerData
                for (auto& rb : frame.rigidBodies) {
                    if (rb.id == entityID) {
                        TrackedMarkerData tm;
                        tm.position = lm.position;
                        tm.index = static_cast<uint8_t>(memberID);
                        rb.markers.push_back(std::move(tm));
                        break;
                    }
                }
            } else if (!lm.occluded) {
                // Standalone tracked point — promote to full trackable (same format
                // as simulator rigid bodies) so it appears as a BlackTrax beacon
                RigidBodyData rb;
                rb.id = lm.id;
                rb.name = std::to_string(lm.id);
                rb.position = lm.position;
                rb.orientation = {0.0, 0.0, 0.0, 1.0}; // identity quaternion
                rb.trackingValid = true;
                rb.meanError = lm.residual;

                // Add the point itself as a tracked marker (index 0)
                TrackedMarkerData tm;
                tm.position = lm.position;
                tm.index = 0;
                rb.markers.push_back(std::move(tm));

                frame.rigidBodies.push_back(std::move(rb));
            }
        }
        frame.labeledMarkers = std::move(remaining);
    }

    // Apply coordinate transform if set
    if (m_transformFunc) {
        m_transformFunc(frame);
    }

    m_frameBuffer.store(frame);
    m_framesReceived.fetch_add(1);

    // FPS calculation
    m_fpsCounter++;
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastFpsCalc);
    if (elapsed.count() >= 1000) {
        m_currentFps.store(static_cast<float>(m_fpsCounter) * 1000.0f / elapsed.count());
        m_fpsCounter = 0;
        m_lastFpsCalc = now;
    }
}
