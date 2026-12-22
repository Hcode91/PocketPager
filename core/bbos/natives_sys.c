/* PocketPager - BlackBerry OS family: device identity and system services
 * for the emulated handheld (a BlackBerry Bold 9000 on OS 5.0). */
#include "natives.h"
#include "bbgfx.h"

#define LOCALE_EN_GB 0x656e4742u
#define LOCALE_EN    0x656e0000u

NAT(k_zero) { UNUSED; ret[0] = 0; return NAT_OK; }
NAT(k_one) { UNUSED; ret[0] = 1; return NAT_OK; }
NAT(k_networkGprs) { UNUSED; ret[0] = 3; return NAT_OK; }  /* RadioInfo.NETWORK_GPRS */
NAT(k_nop) { UNUSED; return NAT_OK; }
NAT(k_hwid) { UNUSED; ret[0] = g_bbDev.hwId; return NAT_OK; }
NAT(k_localeGB) { UNUSED; ret[0] = LOCALE_EN_GB; return NAT_OK; }
NAT(k_width) { UNUSED; ret[0] = (uint32_t)g_bbDev.screenW; return NAT_OK; }
NAT(k_height) { UNUSED; ret[0] = (uint32_t)g_bbDev.screenH; return NAT_OK; }
NAT(k_colors) { UNUSED; ret[0] = 65536; return NAT_OK; }
NAT(k_bitDepth) { UNUSED; ret[0] = g_bbDev.screenW > 480 ? 24 : 16; return NAT_OK; }
NAT(k_ppm) { UNUSED; ret[0] = (uint32_t)g_bbDev.ppm; return NAT_OK; }   /* ~163 dpi */
NAT(k_battery) { UNUSED; ret[0] = 100; return NAT_OK; }
NAT(k_flash) { UNUSED; ret[0] = 1u << 30; return NAT_OK; }
NAT(k_deviceId) { UNUSED; ret[0] = 0x2a9000b8u; return NAT_OK; }
NAT(k_platformVersion) { UNUSED; ret[0] = vm_new_string(vm, g_bbDev.platform); return NAT_OK; }
NAT(k_manufacturer) { UNUSED; ret[0] = vm_new_string(vm, "Research In Motion"); return NAT_OK; }
NAT(k_idleTime) { UNUSED; nat_ret64(ret, 0); return NAT_OK; }
NAT(k_zero64) { UNUSED; nat_ret64(ret, 0); return NAT_OK; }
NAT(k_null) { UNUSED; ret[0] = 0; return NAT_OK; }

/* GPRSInfo.getInfo(GPRSInfo) (OS 6/7): fills in the handset identity, as
 * arrays of decimal digits: field 0 the IMEI, field 1 the IMEISV. A test
 * range number stands in for the IMEI. */
NAT(k_gprsInfo) {
    UNUSED;
    static const char imei[] = "004999010640000", sv[] = "0049990106400000";
    ref_t r0 = vm_new_array(vm, BT_BYTE, NULL, 1, 15), r1 = vm_new_array(vm, BT_BYTE, NULL, 1, 16);
    Obj *o = vm_obj(vm, a[0]), *b0 = vm_obj(vm, r0), *b1 = vm_obj(vm, r1);
    if (!o || o->len < 2 || !b0 || !b1) return NAT_OK;
    for (int i = 0; i < 15; i++) ((uint8_t *)b0->d)[i] = (uint8_t)(imei[i] - '0');
    for (int i = 0; i < 16; i++) ((uint8_t *)b1->d)[i] = (uint8_t)(sv[i] - '0');
    o->d[0] = r0; o->d[1] = r1;
    return NAT_OK;
}

const NatEnt kNativesSys[] = {
    { "net.rim.device.api.system.GPRSInfo.getInfo(Lnet.rim.device.api.system.GPRSInfo;)", k_gprsInfo },
    { "net.rim.device.internal.system.InternalServices.getHardwareID", k_hwid },
    { "net.rim.device.internal.system.InternalServices.getFormFactor", k_zero },
    { "net.rim.device.internal.system.InternalServices.getSafeBootMode", k_zero },
    { "net.rim.device.internal.system.InternalServices.isDeviceSecure", k_zero },
    { "net.rim.device.internal.system.InternalServices.getNetworkTimeOffset", k_zero64 },
    { "net.rim.device.internal.i18n.LocaleInternal.getDefaultLanguageLocale", k_localeGB },
    { "net.rim.device.internal.i18n.LocaleInternal.getDefaultInputLanguageLocale", k_localeGB },
    { "net.rim.device.internal.i18n.LocaleInternal.getDefaultInputVariantLocale", k_localeGB },
    { "net.rim.device.api.ui.Displays.getNumDisplays", k_one },
    /* The Bold 9000 is a 3GPP (GSM/UMTS) phone: it supports that radio family
     * even with no network in reach. With none, RadioInfo.getMCC throws, and
     * games' ad and statistics code (Flurry, RIM's ad SDK) dies on start-up.
     * The radio is on (3GPP active, network type GPRS) but has no signal:
     * connections still fail as before. */
    { "net.rim.device.api.system.RadioInfo.getSupportedWAFsInternal", k_one },
    { "net.rim.device.api.system.RadioInfo.getNetworkType", k_networkGprs },
    { "net.rim.device.api.system.RadioInfo.getActiveWAFs", k_one },
    { "net.rim.device.api.system.Display.getDisplayId", k_zero },
    { "net.rim.device.api.ui.DisplayInstance.getWidth0", k_width },
    { "net.rim.device.api.ui.DisplayInstance.getHeight0", k_height },
    { "net.rim.device.api.ui.DisplayInstance.getNumColorsImpl", k_colors },
    { "net.rim.device.api.ui.DisplayInstance.getBitDepthImpl", k_bitDepth },
    { "net.rim.device.api.ui.DisplayInstance.getHorizontalResolution0", k_ppm },
    { "net.rim.device.api.ui.DisplayInstance.getVerticalResolution0", k_ppm },
    { "net.rim.device.api.ui.DisplayInstance.isRowwiseImpl", k_one },
    { "net.rim.device.api.ui.DisplayInstance.queryOrientation", k_zero },
    { "net.rim.device.api.system.DeviceInfo.getDeviceId", k_deviceId },
    { "net.rim.device.api.system.DeviceInfo.getBatteryLevel", k_battery },
    { "net.rim.device.api.system.DeviceInfo.getPlatformVersion", k_platformVersion },
    { "net.rim.device.api.system.DeviceInfo.getManufacturerName", k_manufacturer },
    { "net.rim.device.api.system.DeviceInfo.getTotalFlashSize", k_flash },
    { "net.rim.device.api.system.DeviceInfo.getIdleTime", k_idleTime },
    { "net.rim.device.api.system.DeviceInfo.isSimulator", k_zero },
    { "net.rim.device.api.system.DeviceInfo.isInProduction", k_one },
    { "net.rim.device.api.system.Branding.getVendorId0", k_zero },
    { "net.rim.device.internal.system.SensorInternal.isSensorPresent", k_zero },
    { NULL, NULL }
};
