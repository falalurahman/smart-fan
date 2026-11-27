// MatterInit.cpp — Matter node lifecycle (no Matter.h dependency)

#include <sdkconfig.h>
#ifdef CONFIG_ESP_MATTER_ENABLE_DATA_MODEL

#include "MatterInit.h"
#include "MatterDeviceProvider.h"
#include <app/server/Server.h>
#include <platform/CHIPDeviceLayer.h>
#include <platform/ConnectivityManager.h>

using namespace esp_matter;

bool MatterInit::_initialized = false;
bool MatterInit::_started     = false;
esp_matter::node_t *MatterInit::_node = nullptr;
std::atomic<bool> MatterInit::_justCommissioned{false};

// ── Device events (run on the CHIP task) ────────────────────────────────────
void MatterInit::eventCB(const ChipDeviceEvent *event, intptr_t /*arg*/) {
    switch (event->Type) {
        case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
            log_i("MatterInit: commissioning complete");
            _justCommissioned.store(true);
            break;

        case chip::DeviceLayer::DeviceEventType::kFabricRemoved: {
            // When the last controller removes the device, reopen the
            // commissioning window so it can be paired again without a reset.
            if (chip::Server::GetInstance().GetFabricTable().FabricCount() == 0) {
                log_i("MatterInit: last fabric removed, reopening commissioning window");
                chip::CommissioningWindowManager &mgr =
                    chip::Server::GetInstance().GetCommissioningWindowManager();
                constexpr auto kTimeout = chip::System::Clock::Seconds16(300);
                if (!mgr.IsCommissioningWindowOpen()) {
                    mgr.OpenBasicCommissioningWindow(
                        kTimeout, chip::CommissioningWindowAdvertisement::kDnssdOnly);
                }
            }
            break;
        }

        case chip::DeviceLayer::DeviceEventType::kBLEDeinitialized:
            log_d("MatterInit: BLE deinitialized, memory reclaimed");
            break;

        default:
            break;
    }
}

// ── Attribute updates → endpoint objects ────────────────────────────────────
// Each endpoint passes `this` as priv_data when it is created, so the SDK hands
// it back here and we can dispatch to the right MatterEndPoint subclass.
esp_err_t MatterInit::attrUpdateCB(
    attribute::callback_type_t type,
    uint16_t endpoint_id, uint32_t cluster_id, uint32_t attribute_id,
    esp_matter_attr_val_t *val, void *priv_data)
{
    if (type == attribute::PRE_UPDATE && priv_data != nullptr) {
        MatterEndPoint *ep = static_cast<MatterEndPoint *>(priv_data);
        return ep->attributeChangeCB(endpoint_id, cluster_id, attribute_id, val)
               ? ESP_OK : ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t MatterInit::identifyCB(
    identification::callback_type_t type,
    uint16_t endpoint_id, uint8_t /*effect_id*/, uint8_t /*effect_variant*/,
    void *priv_data)
{
    if (priv_data != nullptr) {
        MatterEndPoint *ep = static_cast<MatterEndPoint *>(priv_data);
        bool active = (type == identification::START);
        return ep->endpointIdentifyCB(endpoint_id, active) ? ESP_OK : ESP_FAIL;
    }
    return ESP_OK;
}

// ── Lifecycle ───────────────────────────────────────────────────────────────
bool MatterInit::init() {
    if (_initialized) return true;

    // Root node = endpoint 0 with the mandatory Descriptor, Basic Information,
    // Access Control, General Commissioning and Network Commissioning clusters.
    static node::config_t node_config;
    _node = node::create(&node_config, attrUpdateCB, identifyCB);
    if (_node == nullptr) {
        log_e("MatterInit: failed to create Matter node");
        return false;
    }

    _initialized = true;
    log_i("MatterInit: node initialized");
    return true;
}

bool MatterInit::start() {
    if (!_initialized) {
        log_e("MatterInit: call init() before start()");
        return false;
    }
    if (_started) return true;

    // Device identity and setup codes from the MATTER_DEVICE_* build flags.
    // Must happen before esp_matter::start(), which opens the commissioning window.
    MatterDeviceProvider::install();

#if CONFIG_ENABLE_MATTER_OVER_THREAD
    // Native 802.15.4 radio, Thread credentials stored in the "nvs" partition.
    esp_openthread_platform_config_t ot_config;
    memset(&ot_config, 0, sizeof(ot_config));
    ot_config.radio_config.radio_mode            = RADIO_MODE_NATIVE;
    ot_config.host_config.host_connection_mode   = HOST_CONNECTION_MODE_NONE;
    ot_config.port_config.storage_partition_name = "nvs";
    ot_config.port_config.netif_queue_size       = 10;
    ot_config.port_config.task_queue_size        = 10;
    set_openthread_platform_config(&ot_config);
#endif

    esp_err_t err = esp_matter::start(eventCB);
    if (err != ESP_OK) {
        log_e("MatterInit: esp_matter::start() failed: %d", err);
        return false;
    }
    _started = true;
    log_i("MatterInit: Matter stack started");
    return true;
}

// ── Status ──────────────────────────────────────────────────────────────────
bool MatterInit::isCommissioned() {
    if (!_started) return false;
    return chip::Server::GetInstance().GetFabricTable().FabricCount() > 0;
}

bool MatterInit::isConnected() {
    if (!_started) return false;
#if CONFIG_ENABLE_MATTER_OVER_THREAD
    return chip::DeviceLayer::ConnectivityMgr().IsThreadAttached();
#else
    return chip::DeviceLayer::ConnectivityMgr().IsWiFiStationConnected();
#endif
}

bool MatterInit::isCommissioningWindowOpen() {
    if (!_started) return false;
    return chip::Server::GetInstance().GetCommissioningWindowManager()
               .IsCommissioningWindowOpen();
}

bool MatterInit::getAndClearJustCommissioned() {
    return _justCommissioned.exchange(false);
}

void MatterInit::decommission() {
    log_i("MatterInit: factory reset");
    esp_matter::factory_reset();   // erases Matter NVS and reboots
}

// ── Onboarding codes (implemented by MatterDeviceProvider) ──────────────────
String MatterInit::getManualPairingCode() { return MatterDeviceProvider::getManualPairingCode(); }
String MatterInit::getQRCodePayload()     { return MatterDeviceProvider::getQRCodePayload(); }
String MatterInit::getQRCodeUrl()         { return MatterDeviceProvider::getQRCodeUrl(); }
void   MatterInit::printOnboardingCodes() { MatterDeviceProvider::printPairingInfo(); }

#endif // CONFIG_ESP_MATTER_ENABLE_DATA_MODEL
