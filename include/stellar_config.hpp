#pragma once
#include <string>

struct StellarAsset {
    std::string type;    // "native" | "credit_alphanum4" | "credit_alphanum12"
    std::string code;    // empty for native
    std::string issuer;  // empty for native

    std::string label() const { return type == "native" ? "XLM" : code; }

    std::string toQuery(const std::string& prefix) const {
        std::string q = prefix + "_asset_type=" + type;
        if (type != "native") {
            q += "&" + prefix + "_asset_code=" + code;
            q += "&" + prefix + "_asset_issuer=" + issuer;
        }
        return q;
    }
};

namespace StellarConfig {

    // ---- Network switch: true = live (mainnet) prices, false = testnet ----
    constexpr bool USE_MAINNET = true;

    inline const std::string HORIZON_URL = USE_MAINNET
        ? "https://horizon.stellar.org"
        : "https://horizon-testnet.stellar.org";

    // ---- Pair: XLM (base) / USDC (counter) ----
    inline const StellarAsset BASE_ASSET { "native", "", "" };

    inline const StellarAsset COUNTER_ASSET { "credit_alphanum4", "USDC",
        USE_MAINNET
            ? "GA5ZSEJYB37JRC5AVCIA5MOP4RHTM335X2KGX3IHOJAPP5RE34K4KZVN"   // Circle USDC, mainnet
            : "GBBD47IF6LWK7P7MDEVSCWR7DPUWV3NY3DTQEVFL4NAT4AQH3ZLLFLA5"   // Circle USDC, testnet
    };

    // ---- Order book polling ----
    constexpr int ORDERBOOK_DEPTH   = 20;
    constexpr int POLL_INTERVAL_MS  = 2000;
    constexpr int HTTP_TIMEOUT_S    = 10;
    constexpr int SNAPSHOT_RETRIES  = 3;

    // ---- Precision ----
    constexpr int PRICE_DECIMALS    = 7;

    // ---- Helpers ----
    inline std::string pairLabel() {
        return BASE_ASSET.label() + "/" + COUNTER_ASSET.label();
    }

    inline std::string orderBookUrl() {
        return HORIZON_URL + "/order_book?"
             + BASE_ASSET.toQuery("selling") + "&"
             + COUNTER_ASSET.toQuery("buying")
             + "&limit=" + std::to_string(ORDERBOOK_DEPTH);
    }
}