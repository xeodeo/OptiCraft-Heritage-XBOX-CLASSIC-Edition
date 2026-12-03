#ifdef PS2_PLATFORM

#include "ps2/network/Ps2Network.h"

#include "platform/Log.h"
#include "platform/Mutex.h"
#include "ps2/system/Ps2IrxLoader.h"

#include <delaythread.h>
#include <kernel.h>

extern "C" {
#ifdef PS2_REMOTE_DEBUG
#include <ps2ips.h>
#include <ps2ip_rpc.h>

// libps2ips keeps this low-level configuration RPC internal instead of
// exposing it through ps2ips.h. Read the ps2link-owned sm0 address so client
// sockets can bind to the existing interface without replacing its config.
int ps2ipc_ps2ip_getconfig(char *netif_name, t_ip_info *ip_info);
#else
#include <ps2ip.h>
#include <sys/socket.h>
#endif
}

#include <atomic>
#include <cstdio>
#include <mutex>

namespace
{
PlatformMutex s_initMutex;
std::atomic_bool s_ready{false};
std::atomic_bool s_initializing{false};
bool s_stackInitialized = false;
std::uint32_t s_localAddressNetworkOrder = 0;

void formatIpv4(std::uint32_t networkOrder, char* out, std::size_t outSize)
{
    const auto* b = reinterpret_cast<const unsigned char*>(&networkOrder);
    std::snprintf(out, outSize, "%u.%u.%u.%u",
                  static_cast<unsigned>(b[0]),
                  static_cast<unsigned>(b[1]),
                  static_cast<unsigned>(b[2]),
                  static_cast<unsigned>(b[3]));
}

void logSm0Config(const char* stage, const t_ip_info& info)
{
    char ipStr[20], maskStr[20], gwStr[20];
    formatIpv4(info.ipaddr.s_addr, ipStr, sizeof(ipStr));
    formatIpv4(info.netmask.s_addr, maskStr, sizeof(maskStr));
    formatIpv4(info.gw.s_addr, gwStr, sizeof(gwStr));
    MC_LOG_INFO("network", "[PS2] sm0 (%s): ip=%s mask=%s gw=%s dhcp=%u status=%u\n",
                stage, ipStr, maskStr, gwStr,
                static_cast<unsigned>(info.dhcp_enabled),
                static_cast<unsigned>(info.dhcp_status));
    McLog::flush();
}

void loadNetworkModules()
{
    // Modern EE ps2ip keeps lwIP on the EE. Only the Ethernet driver and
    // NETMAN bridge are required on the IOP; ps2ip-nm.irx is intentionally not
    // loaded because that is the alternative IOP-side TCP/IP stack.
    const int dev9 = Ps2IrxLoader::load("irx/ps2dev9.irx", "host:ps2dev9.irx");
    const int netman = Ps2IrxLoader::load("irx/netman.irx", "host:netman.irx");
    const int smap = Ps2IrxLoader::load("irx/smap.irx", "host:smap.irx");

    // A loader such as ps2link/OPL may already have one or more of these IRXs
    // resident, in which case a duplicate load can return an error. Do not fail
    // solely on the loader return values; the sm0 interface check below is the
    // definitive test that the Ethernet path came up.
    MC_LOG_INFO("network", "[PS2] IRX network load: dev9=%d netman=%d smap=%d\n",
                dev9, netman, smap);
    McLog::flush();
}

bool startStackAndDhcp()
{
    if (s_stackInitialized)
        return true;

#ifdef PS2_REMOTE_DEBUG
    // ps2link already owns DEV9/SMAP and PS2IP-NM, but it does not load the
    // ps2ips RPC socket server. Load only that bridge module; reloading the
    // hardware/network stack would compete with ps2link and break remote I/O.
    MC_LOG_INFO("network", "[PS2] loading ps2ips RPC bridge for ps2link stack\n");
    McLog::flush();
    const int ps2ips = Ps2IrxLoader::load("irx/ps2ips.irx", "host:ps2ips.irx");
    if (ps2ips < 0)
    {
        // ps2ip_init() retries SIF RPC binding forever when no PS2IPS server is
        // present. Fail here instead of freezing the multiplayer worker/UI.
        MC_LOG_ERROR("network", "[PS2] ps2ips.irx unavailable; refusing blocking RPC bind\n");
        return false;
    }

    MC_LOG_INFO("network", "[PS2] ps2ips RPC bridge loaded id=%d; binding EE client\n", ps2ips);
    McLog::flush();
    if (ps2ip_init() < 0)
    {
        MC_LOG_ERROR("network", "[PS2] ps2ips RPC initialization failed\n");
        return false;
    }

    s_stackInitialized = true;
    MC_LOG_INFO("network", "[PS2] ps2ips RPC client ready; preserving ps2link network config\n");

    // Keep the exact network-order address returned by PS2IP-NM. Reusing the
    // binary value avoids reparsing it through the incompatible EE inet_aton()
    // path before the explicit client bind.
    t_ip_info info{};
    if (ps2ipc_ps2ip_getconfig(const_cast<char *>("sm0"), &info) > 0)
        s_localAddressNetworkOrder = info.ipaddr.s_addr;
    else
    {
        MC_LOG_WARN("network", "[PS2] failed to read ps2link sm0 configuration through ps2ips\n");
    }

    McLog::flush();
    return true;
#else
    loadNetworkModules();

    // ps2ipInit initializes NETMAN itself, then registers the EE-side lwIP
    // stack as sm0. Calling NetManInit a second time here is unnecessary and
    // can make ownership/deinit semantics ambiguous.
    ip4_addr ip{};
    ip4_addr mask{};
    ip4_addr gateway{};
#ifdef PS2_STATIC_IP_BYTES
    // 30-11-2026: diagnostico netlog. En casa del usuario el DHCP lwIP tardaba
    // demasiado o fallaba y dejaba al PS2 sin IP util; Battlefield si conecta
    // porque usa la config guardada en MC por el Network Adapter Startup Disc,
    // pero nosotros arrancamos lwIP de cero. IP estatica saca DHCP del medio.
    //  -DPS2_STATIC_IP_BYTES=192,168,0,42
    //  -DPS2_STATIC_MASK_BYTES=255,255,255,0
    //  -DPS2_STATIC_GATEWAY_BYTES=192,168,0,1
    // Wrapper variadico para que el preprocesador expanda primero la lista
    // 192,168,0,42 y despues la pase como cuatro args a IP4_ADDR(a,b,c,d).
    #define OC_IP4_ADDR_SPLIT(ip, ...) IP4_ADDR((ip), __VA_ARGS__)
    OC_IP4_ADDR_SPLIT(&ip, PS2_STATIC_IP_BYTES);
    OC_IP4_ADDR_SPLIT(&mask, PS2_STATIC_MASK_BYTES);
    OC_IP4_ADDR_SPLIT(&gateway, PS2_STATIC_GATEWAY_BYTES);
    #undef OC_IP4_ADDR_SPLIT
#else
    IP4_ADDR(&ip, 169, 254, 0, 1);
    IP4_ADDR(&mask, 255, 255, 0, 0);
    IP4_ADDR(&gateway, 0, 0, 0, 0);
#endif
    char initIpStr[20], initMaskStr[20], initGwStr[20];
    formatIpv4(ip.addr, initIpStr, sizeof(initIpStr));
    formatIpv4(mask.addr, initMaskStr, sizeof(initMaskStr));
    formatIpv4(gateway.addr, initGwStr, sizeof(initGwStr));
    MC_LOG_INFO("network", "[PS2] calling ps2ipInit ip=%s mask=%s gw=%s\n",
                initIpStr, initMaskStr, initGwStr);
    McLog::flush();
    const int initRc = ps2ipInit(&ip, &mask, &gateway);
    if (initRc < 0)
    {
        MC_LOG_ERROR("network", "[PS2] ps2ipInit failed rc=%d\n", initRc);
        McLog::flush();
        return false;
    }

    MC_LOG_INFO("network", "[PS2] ps2ipInit OK rc=%d\n", initRc);
    McLog::flush();

    t_ip_info info{};
    if (!ps2ip_getconfig(const_cast<char *>("sm0"), &info))
    {
        MC_LOG_ERROR("network", "[PS2] network interface sm0 was not registered\n");
        McLog::flush();
        ps2ipDeinit();
        return false;
    }
    logSm0Config("before-setconfig", info);

#ifdef PS2_STATIC_IP_BYTES
    MC_LOG_INFO("network", "[PS2] sm0 registered, applying static IP\n");
    McLog::flush();
    info.dhcp_enabled = 0;
    // info.{ipaddr,netmask,gw} son struct in_addr (BSD) e ip es ip4_addr (lwIP);
    // el valor NBO esta en .addr en uno y .s_addr en el otro, asi que copiamos
    // el bruto en vez de asignar struct a struct, que no convierte entre tipos.
    info.ipaddr.s_addr = ip.addr;
    info.netmask.s_addr = mask.addr;
    info.gw.s_addr = gateway.addr;
#else
    MC_LOG_INFO("network", "[PS2] sm0 registered, enabling DHCP\n");
    McLog::flush();
    info.dhcp_enabled = 1;
#endif
    const int setRc = ps2ip_setconfig(&info);
    if (!setRc)
    {
        MC_LOG_ERROR("network", "[PS2] ps2ip_setconfig failed rc=%d\n", setRc);
        McLog::flush();
        ps2ipDeinit();
        return false;
    }

    // Keep the stack resident even if the first DHCP wait times out. DHCP can
    // finish later (for example after a cable is connected), and the next
    // connection attempt can then succeed without reinitializing lwIP.
    s_stackInitialized = true;
#ifdef PS2_STATIC_IP_BYTES
    {
        // Configure DNS when DHCP is off; otherwise gethostbyname_r has 0.0.0.0.
        ip4_addr dns0{};
        ip4_addr dns1{};
#ifdef PS2_STATIC_DNS_BYTES
        #define OC_DNS4_SPLIT(ip, ...) IP4_ADDR((ip), __VA_ARGS__)
        OC_DNS4_SPLIT(&dns0, PS2_STATIC_DNS_BYTES);
        #undef OC_DNS4_SPLIT
#else
        dns0 = gateway;
#endif
        IP4_ADDR(&dns1, 1, 1, 1, 1);
        ip_addr_t primary = IPADDR4_INIT(dns0.addr);
        ip_addr_t secondary = IPADDR4_INIT(dns1.addr);
        dns_setserver(0, &primary);
        dns_setserver(1, &secondary);
        char dns0Str[20], dns1Str[20];
        formatIpv4(dns0.addr, dns0Str, sizeof(dns0Str));
        formatIpv4(dns1.addr, dns1Str, sizeof(dns1Str));
        MC_LOG_INFO("network", "[PS2] static DNS configured: primary=%s secondary=%s\n", dns0Str, dns1Str);
    }
    MC_LOG_INFO("network", "[PS2] ps2ip_setconfig OK rc=%d (static IP mode)\n", setRc);
#else
    MC_LOG_INFO("network", "[PS2] ps2ip_setconfig OK rc=%d (DHCP client started)\n", setRc);
#endif
    McLog::flush();
    return true;
#endif
}
}

namespace Ps2Network
{
bool initialize()
{
#ifdef NO_NETWORK
    return false;
#else
    if (s_ready.load(std::memory_order_acquire))
        return true;

    MC_LOG_INFO("network", "[PS2] network initialize entered\n");
    McLog::flush();

    // Only hold s_initMutex for the short ps2ipInit / ps2ip_setconfig calls,
    // never across the 3-10 s grace-period DelayThread.
    bool isOwner = false;
    {
        std::lock_guard<PlatformMutex> guard(s_initMutex);
        if (s_ready.load(std::memory_order_relaxed))
            return true;
        if (!s_initializing.load(std::memory_order_relaxed))
        {
            if (!startStackAndDhcp())
                return false;
            s_initializing.store(true, std::memory_order_release);
            isOwner = true;
        }
    }

    if (!isOwner)
    {
        while (s_initializing.load(std::memory_order_acquire) &&
               !s_ready.load(std::memory_order_acquire))
        {
            DelayThread(50 * 1000);
        }
        return s_ready.load(std::memory_order_acquire);
    }

#ifndef PS2_REMOTE_DEBUG
    // Leave DHCP alone while lwIP negotiates the lease. Repeated EE-side
    // ps2ip_getconfig()/NETMAN RPCs during this window have caused intermittent
    // IOP stalls on real hardware, including loss of PAD input. The network
    // workers can safely wait here without holding s_initMutex.
#ifdef PS2_STATIC_IP_BYTES
    // Static IP skips DHCP negotiation; wait briefly for SMAP PHY link-up.
    constexpr int kDhcpGracePeriodUs = 3000000;
#else
    constexpr int kDhcpGracePeriodUs = 10000000;
#endif
    DelayThread(kDhcpGracePeriodUs);

    {
        std::lock_guard<PlatformMutex> guard(s_initMutex);
        t_ip_info resolved{};
        if (ps2ip_getconfig(const_cast<char *>("sm0"), &resolved))
        {
            s_localAddressNetworkOrder = resolved.ipaddr.s_addr;
            logSm0Config("resolved", resolved);
            const ip_addr_t *curDns = dns_getserver(0);
            if (curDns == nullptr || ip_addr_isany(curDns))
            {
                ip4_addr fallback0{};
                ip4_addr fallback1{};
                if (resolved.gw.s_addr != 0)
                    fallback0.addr = resolved.gw.s_addr;
                else
                    IP4_ADDR(&fallback0, 1, 1, 1, 1);
                IP4_ADDR(&fallback1, 8, 8, 8, 8);
                ip_addr_t p0 = IPADDR4_INIT(fallback0.addr);
                ip_addr_t p1 = IPADDR4_INIT(fallback1.addr);
                dns_setserver(0, &p0);
                dns_setserver(1, &p1);
                char dnsStr[20];
                formatIpv4(fallback0.addr, dnsStr, sizeof(dnsStr));
                MC_LOG_INFO("network", "[PS2] DNS fallback configured: primary=%s secondary=8.8.8.8\n", dnsStr);
            }
        }
        else
        {
            MC_LOG_ERROR("network", "[PS2] ps2ip_getconfig(sm0) failed after grace period\n");
            McLog::flush();
        }
    }
#endif

    s_ready.store(true, std::memory_order_release);
    s_initializing.store(false, std::memory_order_release);
#ifdef PS2_REMOTE_DEBUG
    MC_LOG_INFO("network", "[PS2] ps2link shared network ready; enabling socket attempts\n");
#elif defined(PS2_STATIC_IP_BYTES)
    MC_LOG_INFO("network", "[PS2] static IP grace period complete; enabling socket attempts\n");
#else
    MC_LOG_INFO("network", "[PS2] DHCP grace period complete; enabling socket attempts\n");
#endif
    McLog::flush();
    return true;
#endif
}

bool isReady()
{
    return s_ready.load(std::memory_order_acquire);
}

bool localAddressNetworkOrder(std::uint32_t &address)
{
    std::lock_guard<PlatformMutex> guard(s_initMutex);
    if (s_localAddressNetworkOrder == 0)
        return false;
    address = s_localAddressNetworkOrder;
    return true;
}
}

#endif
