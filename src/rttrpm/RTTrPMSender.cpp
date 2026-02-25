#include "rttrpm/RTTrPMSender.h"
#include <spdlog/spdlog.h>
#include <chrono>

#pragma comment(lib, "ws2_32.lib")

RTTrPMSender::RTTrPMSender(FrameBuffer& frameBuffer, CoordinateTransform& transform)
    : m_frameBuffer(frameBuffer)
    , m_transform(transform)
{
    memset(&m_destAddr, 0, sizeof(m_destAddr));
}

RTTrPMSender::~RTTrPMSender() {
    stop();
}

bool RTTrPMSender::start(const RTTrPMConfig& config) {
    if (m_running.load()) {
        spdlog::warn("RTTrPM sender already running");
        return false;
    }

    m_config = config;

    // Initialize Winsock
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        spdlog::error("WSAStartup failed: {}", WSAGetLastError());
        return false;
    }
    m_wsaInitialized = true;

    // Create UDP socket
    m_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (m_socket == INVALID_SOCKET) {
        spdlog::error("Failed to create UDP socket: {}", WSAGetLastError());
        WSACleanup();
        m_wsaInitialized = false;
        return false;
    }

    // Set up destination address
    m_destAddr.sin_family = AF_INET;
    m_destAddr.sin_port = htons(m_config.port);
    inet_pton(AF_INET, m_config.destinationAddress.c_str(), &m_destAddr.sin_addr);

    // Set multicast TTL only if destination is a multicast address (224.0.0.0 - 239.255.255.255)
    uint32_t addr = ntohl(m_destAddr.sin_addr.s_addr);
    if ((addr >> 28) == 0xE) {
        int ttl = 32;
        setsockopt(m_socket, IPPROTO_IP, IP_MULTICAST_TTL,
                   reinterpret_cast<const char*>(&ttl), sizeof(ttl));
    }

    m_packetId = 0;
    m_packetsSent.store(0);
    m_bytesSent.store(0);
    m_running.store(true);

    m_thread = std::thread(&RTTrPMSender::sendLoop, this);

    spdlog::info("RTTrPM sender started: {}:{} @ {}Hz",
                 m_config.destinationAddress, m_config.port, m_config.sendRateHz);
    return true;
}

void RTTrPMSender::stop() {
    if (!m_running.load()) return;

    m_running.store(false);
    if (m_thread.joinable()) {
        m_thread.join();
    }

    if (m_socket != INVALID_SOCKET) {
        closesocket(m_socket);
        m_socket = INVALID_SOCKET;
    }

    if (m_wsaInitialized) {
        WSACleanup();
        m_wsaInitialized = false;
    }

    spdlog::info("RTTrPM sender stopped. Total packets sent: {}", m_packetsSent.load());
}

void RTTrPMSender::sendLoop() {
    using clock = std::chrono::steady_clock;

    auto interval = std::chrono::microseconds(
        static_cast<int64_t>(1'000'000.0 / m_config.sendRateHz));
    auto nextSend = clock::now();

    // For measuring actual send rate
    auto rateStart = clock::now();
    uint64_t rateCounter = 0;

    while (m_running.load()) {
        nextSend += interval;

        MocapFrame frame = m_frameBuffer.load();

        // Skip sending if no data available yet
        if (frame.rigidBodies.empty() && frame.labeledMarkers.empty()) {
            std::this_thread::sleep_until(nextSend);
            continue;
        }

        // Apply coordinate transform only to the output copy
        m_transform.transformFrame(frame);

        auto packet = m_builder.buildPacket(
            frame, m_packetId++, m_config.context, m_config.buildConfig);

        // Log first non-empty packet for debugging (full hex dump)
        if (m_packetId == 1) {
            std::string hex;
            for (size_t i = 0; i < packet.size(); i++) {
                char buf2[4];
                snprintf(buf2, sizeof(buf2), "%02X ", packet[i]);
                hex += buf2;
                if ((i + 1) % 16 == 0) hex += "\n";
            }
            spdlog::info("RTTrPM first packet ({} bytes):\n{}", packet.size(), hex);

            // Decode header for verification
            spdlog::info("  Header: IntSig={:02X}{:02X} FltSig={:02X}{:02X} Ver={:02X}{:02X}",
                packet[0], packet[1], packet[2], packet[3], packet[4], packet[5]);
            spdlog::info("  PktID={:02X}{:02X}{:02X}{:02X} Fmt={:02X} Size={:02X}{:02X} Ctx={:02X}{:02X}{:02X}{:02X} Mods={:02X}",
                packet[6], packet[7], packet[8], packet[9], packet[10],
                packet[11], packet[12],
                packet[13], packet[14], packet[15], packet[16], packet[17]);

            spdlog::info("Frame: {} rigid bodies, {} labeled markers",
                frame.rigidBodies.size(), frame.labeledMarkers.size());
            for (const auto& rb : frame.rigidBodies) {
                spdlog::info("  RB '{}' pos=({:.3f},{:.3f},{:.3f}) tracking={}",
                    rb.name, rb.position.x, rb.position.y, rb.position.z, rb.trackingValid);
            }
            for (const auto& lm : frame.labeledMarkers) {
                spdlog::info("  Marker {} pos=({:.3f},{:.3f},{:.3f}) active={} occluded={}",
                    lm.id, lm.position.x, lm.position.y, lm.position.z, lm.active, lm.occluded);
            }
        }

        int sent = sendto(m_socket,
                          reinterpret_cast<const char*>(packet.data()),
                          static_cast<int>(packet.size()),
                          0,
                          reinterpret_cast<sockaddr*>(&m_destAddr),
                          sizeof(m_destAddr));

        if (sent == SOCKET_ERROR) {
            spdlog::warn("sendto failed: {}", WSAGetLastError());
        } else {
            m_packetsSent.fetch_add(1);
            m_bytesSent.fetch_add(static_cast<uint64_t>(sent));
        }

        // Measure actual rate every second
        rateCounter++;
        auto now = clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - rateStart);
        if (elapsed.count() >= 1000) {
            m_measuredRate.store(static_cast<float>(rateCounter) * 1000.0f / elapsed.count());
            rateCounter = 0;
            rateStart = now;
        }

        std::this_thread::sleep_until(nextSend);
    }
}
