#include "ui_i18n.h"

namespace octans_ui {

UiLanguage DetectSystemLanguage() {
    LANGID lid = GetUserDefaultUILanguage();
    if (lid == 0) {
        lid = GetSystemDefaultUILanguage();
    }
    WORD prim = PRIMARYLANGID(lid);
    WORD sub  = SUBLANGID(lid);

    if (prim == LANG_CHINESE) {
        if (sub == SUBLANG_CHINESE_TRADITIONAL ||
            sub == SUBLANG_CHINESE_HONGKONG ||
            sub == SUBLANG_CHINESE_MACAU) {
            return UI_LANG_ZH_TW;
        }
        return UI_LANG_ZH_CN;
    }
    if (prim == LANG_JAPANESE) return UI_LANG_JA;
    if (prim == LANG_KOREAN)   return UI_LANG_KO;
    if (prim == LANG_RUSSIAN)  return UI_LANG_RU;

    if (prim == 0) {
        TIME_ZONE_INFORMATION tzi = {};
        if (GetTimeZoneInformation(&tzi) != TIME_ZONE_ID_INVALID) {
            if (tzi.Bias == -480) return UI_LANG_ZH_CN;
            if (tzi.Bias == -540) return UI_LANG_JA;
            if (tzi.Bias == -180) return UI_LANG_RU;
        }
    }
    return UI_LANG_EN;
}

const wchar_t *GetLanguageCode(UiLanguage lang) {
    switch (lang) {
        case UI_LANG_ZH_CN: return L"zh-CN";
        case UI_LANG_ZH_TW: return L"zh-TW";
        case UI_LANG_EN:    return L"en";
        case UI_LANG_JA:    return L"ja";
        case UI_LANG_KO:    return L"ko";
        case UI_LANG_RU:    return L"ru";
        default:            return L"zh-CN";
    }
}

const wchar_t *GetLanguageNativeName(UiLanguage lang) {
    switch (lang) {
        case UI_LANG_ZH_CN: return L"\u7b80\u4f53\u4e2d\u6587";
        case UI_LANG_ZH_TW: return L"\u7e41\u9ad4\u4e2d\u6587";
        case UI_LANG_EN:    return L"English";
        case UI_LANG_JA:    return L"\u65e5\u672c\u8a9e";
        case UI_LANG_KO:    return L"\ud55c\uad6d\uc5b4";
        case UI_LANG_RU:    return L"\u0420\u0443\u0441\u0441\u043a\u0438\u0439";
        default:            return L"\u7b80\u4f53\u4e2d\u6587";
    }
}

bool ParseLanguageCode(const wchar_t *code, UiLanguage *out_lang) {
    if (!code || !code[0] || !out_lang) return false;
    if (_wcsicmp(code, L"zh-CN") == 0 || _wcsicmp(code, L"zh") == 0) {
        *out_lang = UI_LANG_ZH_CN;
        return true;
    }
    if (_wcsicmp(code, L"zh-TW") == 0 || _wcsicmp(code, L"zh-HK") == 0) {
        *out_lang = UI_LANG_ZH_TW;
        return true;
    }
    if (_wcsicmp(code, L"en") == 0 || _wcsicmp(code, L"en-US") == 0) {
        *out_lang = UI_LANG_EN;
        return true;
    }
    if (_wcsicmp(code, L"ja") == 0 || _wcsicmp(code, L"ja-JP") == 0) {
        *out_lang = UI_LANG_JA;
        return true;
    }
    if (_wcsicmp(code, L"ko") == 0 || _wcsicmp(code, L"ko-KR") == 0) {
        *out_lang = UI_LANG_KO;
        return true;
    }
    if (_wcsicmp(code, L"ru") == 0 || _wcsicmp(code, L"ru-RU") == 0) {
        *out_lang = UI_LANG_RU;
        return true;
    }
    return false;
}

/* Pure read-only static string table indexed [StrId][UiLanguage] — O(1), zero heap allocations. */
static const wchar_t * const kStrings[STR_COUNT][UI_LANG_COUNT] = {
    /* STR_CONN_BT */
    { L"\u84dd\u7259", L"\u85cd\u7259", L"BT", L"BT", L"BT", L"BT" },
    /* STR_CONN_WIRED */
    { L"\u6709\u7ebf", L"\u6709\u7dda", L"Wired", L"\u6709\u7dda", L"\uc720\uc120", L"\u041f\u0440\u043e\u0432\u043e\u0434" },
    /* STR_CONN_NEARLINK */
    { L"\u661f\u95ea", L"\u661f\u9583", L"NearLink", L"NearLink", L"NearLink", L"NearLink" },
    /* STR_PWR_OFFLINE */
    { L"\u79bb\u7ebf", L"\u96e2\u7dda", L"Offline", L"\u30aa\u30d5\u30e9\u30a4\u30f3", L"\uc624\ud504\ub77c\uc778", L"\u041d\u0435 \u0432 \u0441\u0435\u0442\u0438" },
    /* STR_PWR_SLEEPING */
    { L"\u4f11\u7720", L"\u4f11\u7720", L"Sleep", L"\u30b9\u30ea\u30fc\u30d7", L"\uc808\uc804", L"\u0421\u043e\u043d" },
    /* STR_PWR_CHARGING */
    { L"\u5145\u7535\u4e2d", L"\u5145\u96fb\u4e2d", L"Charging", L"\u5145\u96fb\u4e2d", L"\ucda9\uc804 \uc911", L"\u0417\u0430\u0440\u044f\u0434\u043a\u0430" },
    /* STR_PWR_FULL */
    { L"\u5df2\u5145\u6ee1", L"\u5df2\u5145\u6eff", L"Full", L"\u6e80\u5145\u96fb", L"\uc644\ucda9", L"\u0417\u0430\u0440\u044f\u0436\u0435\u043d\u043e" },
    /* STR_PWR_LOW */
    { L"\u4f4e\u7535\u91cf", L"\u4f4e\u96fb\u91cf", L"Low", L"\u4f4e\u96fb\u6c60", L"\ubd80\uc871", L"\u041d\u0438\u0437\u043a\u0438\u0439" },
    /* STR_PWR_ESTIMATED */
    { L"\u4f30\u7b97", L"\u4f30\u7b97", L"Est.", L"\u63a8\u5b9a", L"\ucd94\uc815", L"\u041f\u0440\u0438\u0431\u043b." },
    /* STR_PWR_UNKNOWN_LEVEL */
    { L"\u7535\u91cf\u672a\u77e5", L"\u96fb\u91cf\u672a\u77e5", L"Battery unknown", L"\u6b8b\u91cf\u4e0d\u660e", L"\uc794\ub7c9 \ubbf8\uc0c1", L"\u0417\u0430\u0440\u044f\u0434 \u043d\u0435\u0438\u0437\u0432\u0435\u0441\u0442\u0435\u043d" },
    /* STR_PWR_CONNECTED */
    { L"\u5df2\u8fde\u63a5", L"\u5df2\u9023\u7dda", L"Connected", L"\u63a5\u7d9a\u6e08\u307f", L"\uc5f0\uacb0\ub428", L"\u041f\u043e\u0434\u043a\u043b." },
    /* STR_CASE_PREFIX */
    { L"\u5145\u7535\u76d2", L"\u5145\u96fb\u76d2", L"Case ", L"\u30b1\u30fc\u30b9", L"\ucf00\uc774\uc2a4", L"\u041a\u0435\u0439\u0441 " },
    /* STR_SIGNAL_FMT */
    { L" \u00b7 \u4fe1\u53f7 %d%%", L" \u00b7 \u8a0a\u865f %d%%", L" \u00b7 Signal %d%%", L" \u00b7 \u96fb\u6ce2 %d%%", L" \u00b7 \uc2e0\ud638 %d%%", L" \u00b7 \u0421\u0438\u0433\u043d\u0430\u043b %d%%" },
    /* STR_VOLTAGE_EST */
    { L" \u00b7 \u7535\u538b\u4f30\u7b97", L" \u00b7 \u96fb\u58d3\u4f30\u7b97", L" \u00b7 Voltage est.", L" \u00b7 \u96fb\u5727\u63a8\u5b9a", L" \u00b7 \uc804\uc555 \ucd94\uc815", L" \u00b7 \u041e\u0446\u0435\u043d\u043a\u0430 \u0412" },
    /* STR_UPDATED_NOW */
    { L" \u00b7 \u521a\u521a\u66f4\u65b0", L" \u00b7 \u525b\u525b\u66f4\u65b0", L" \u00b7 Just now", L" \u00b7 \u305f\u3063\u305f\u4eca", L" \u00b7 \ubc29\uae08", L" \u00b7 \u0422\u043e\u043b\u044c\u043a\u043e \u0447\u0442\u043e" },
    /* STR_UPDATED_SEC_FMT */
    { L" \u00b7 %us \u524d", L" \u00b7 %us \u524d", L" \u00b7 %us ago", L" \u00b7 %u\u79d2\u524d", L" \u00b7 %u\ucd08 \uc804", L" \u00b7 %u\u0441 \u043d\u0430\u0437\u0430\u0434" },
    /* STR_UPDATED_MIN_FMT */
    { L" \u00b7 %um \u524d", L" \u00b7 %um \u524d", L" \u00b7 %um ago", L" \u00b7 %u\u5206\u524d", L" \u00b7 %u\ubd84 \uc804", L" \u00b7 %u\u043c \u043d\u0430\u0437\u0430\u0434" },

    /* STR_PANEL_SCANNING */
    { L"\u00b7 \u626b\u63cf\u4e2d", L"\u00b7 \u6383\u63cf\u4e2d", L"\u00b7 Scanning", L"\u00b7 \u691c\u7d22\u4e2d", L"\u00b7 \uac80\uc0c9 \uc911", L"\u00b7 \u041f\u043e\u0438\u0441\u043a" },
    /* STR_PANEL_DEV_ONE */
    { L"\u00b7 1 \u53f0\u8bbe\u5907", L"\u00b7 1 \u53f0\u88dd\u7f6e", L"\u00b7 1 device", L"\u00b7 1\u53f0", L"\u00b7 1\ub300", L"\u00b7 1 \u0443\u0441\u0442\u0440." },
    /* STR_PANEL_DEV_MANY_FMT */
    { L"\u00b7 %u \u53f0\u8bbe\u5907", L"\u00b7 %u \u53f0\u88dd\u7f6e", L"\u00b7 %u devices", L"\u00b7 %u\u53f0", L"\u00b7 %u\ub300", L"\u00b7 %u \u0443\u0441\u0442\u0440." },
    /* STR_PANEL_NO_DEV */
    { L"\u00b7 \u65e0\u8bbe\u5907", L"\u00b7 \u7121\u88dd\u7f6e", L"\u00b7 No devices", L"\u00b7 \u306a\u3057", L"\u00b7 \uc5c6\uc74c", L"\u00b7 \u041d\u0435\u0442 \u0443\u0441\u0442\u0440." },
    /* STR_PANEL_REFRESHED */
    { L"\u00b7 \u5df2\u5237\u65b0", L"\u00b7 \u5df2\u5237\u65b0", L"\u00b7 Updated", L"\u00b7 \u66f4\u65b0\u6e08", L"\u00b7 \uc0c8\ub85c\uace0\uce68", L"\u00b7 \u041e\u0431\u043d\u043e\u0432\u043b." },
    /* STR_UNKNOWN_DEVICE */
    { L"\u672a\u77e5\u8bbe\u5907", L"\u672a\u77e5\u88dd\u7f6e", L"Unknown Device", L"\u4e0d\u660e\u306a\u30c7\u30d0\u30a4\u30b9", L"\uc54c \uc218 \uc5c6\ub294 \uc7a5\uce58", L"\u041d\u0435\u0438\u0437\u0432\u0435\u0441\u0442\u043d\u043e\u0435" },
    /* STR_EMPTY_NO_WIRELESS */
    { L"\u672a\u68c0\u6d4b\u5230\u65e0\u7ebf\u5916\u8bbe", L"\u672a\u5075\u6e2c\u5230\u7121\u7dda\u5916\u8a2d", L"No wireless devices found", L"\u30ef\u30a4\u30e4\u30ec\u30b9\u6a5f\u5668\u304c\u3042\u308a\u307e\u305b\u3093", L"\ubb34\uc120 \uc7a5\uce58\ub97c \ucc3e\uc744 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4", L"\u0423\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u0430 \u043d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d\u044b" },
    /* STR_BTN_SCAN_DEVICES */
    { L"\u626b\u63cf\u8bbe\u5907", L"\u6383\u63cf\u88dd\u7f6e", L"Scan Devices", L"\u30c7\u30d0\u30a4\u30b9\u691c\u7d22", L"\uc7a5\uce58 \uac80\uc0c9", L"\u041f\u043e\u0438\u0441\u043a \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432" },
    /* STR_SCAN_DONE_FMT */
    { L"\u626b\u63cf\u5b8c\u6210 \u00b7 \u53d1\u73b0 %u \u53f0\u8bbe\u5907", L"\u6383\u63cf\u5b8c\u6210 \u00b7 \u767c\u73fe %u \u53f0\u88dd\u7f6e", L"Scan done \u00b7 Found %u", L"\u691c\u7d22\u5b8c\u4e86 \u00b7 %u\u53f0\u691c\u51fa", L"\uac80\uc0c9 \uc644\ub8cc \u00b7 %u\ub300 \ubc1c\uacac", L"\u0413\u043e\u0442\u043e\u0432\u043e \u00b7 \u041d\u0430\u0439\u0434\u0435\u043d\u043e: %u" },
    /* STR_SCAN_DONE_EMPTY */
    { L"\u626b\u63cf\u5b8c\u6210 \u00b7 \u6682\u672a\u53d1\u73b0\u65e0\u7ebf\u5916\u8bbe", L"\u6383\u63cf\u5b8c\u6210 \u00b7 \u66ab\u7121\u7121\u7dda\u5916\u8a2d", L"Scan done \u00b7 None found", L"\u691c\u7d22\u5b8c\u4e86 \u00b7 \u691c\u51fa\u306a\u3057", L"\uac80\uc0c9 \uc644\ub8cc \u00b7 \uc7a5\uce58 \uc5c6\uc74c", L"\u0413\u043e\u0442\u043e\u0432\u043e \u00b7 \u041d\u0438\u0447\u0435\u0433\u043e \u043d\u0435 \u043d\u0430\u0439\u0434\u0435\u043d\u043e" },
    /* STR_SCAN_PHRASE_0 */
    { L"\u6b63\u5728\u63a2\u6d4b\u9644\u8fd1\u7684 2.4G \u4e0e\u84dd\u7259\u8bbe\u5907", L"\u6b63\u5728\u5075\u6e2c\u9644\u8fd1\u7684 2.4G \u8207\u85cd\u7259\u88dd\u7f6e", L"Detecting nearby 2.4G & Bluetooth...", L"\u8fd1\u304f\u306e 2.4G / Bluetooth \u3092\u691c\u51fa\u4e2d", L"\uc8fc\ubcc0 2.4G \ubc0f \ube14\ub8e8\ud22c\uc2a4 \uc7a5\uce58 \uac80\uc0c9 \uc911", L"\u041f\u043e\u0438\u0441\u043a \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432 2.4G \u0438 Bluetooth..." },
    /* STR_SCAN_PHRASE_1 */
    { L"\u5168\u76d8\u534f\u8bae\u5339\u914d\u4e2d\uff0c\u8bf7\u7a0d\u5019\u7247\u523b", L"\u5168\u9762\u5354\u8b70\u5339\u914d\u4e2d\uff0c\u8acb\u7a0d\u5019\u7247\u523b", L"Matching device protocols...", L"\u30d7\u30ed\u30c8\u30b3\u30eb\u3092\u7167\u5408\u4e2d...", L"\uc7a5\uce58 \ud504\ub85c\ud1a0\ucf5c \uc77c\uce58 \ud655\uc778 \uc911...", L"\u041f\u043e\u0434\u0431\u043e\u0440 \u043f\u0440\u043e\u0442\u043e\u043a\u043e\u043b\u043e\u0432..." },
    /* STR_SCAN_PHRASE_2 */
    { L"\u626b\u63cf\u7565\u5fae\u8017\u65f6\uff0c\u8bf7\u8010\u5fc3\u7b49\u5f85", L"\u6383\u63cf\u7565\u9700\u6642\u9593\uff0c\u8acb\u8010\u5fc3\u7b49\u5f85", L"Scanning takes a moment, please wait", L"\u30b9\u30ad\u30e3\u30f3\u4e2d\u3067\u3059\u3002\u3057\u3070\u3089\u304f\u304a\u5f85\u3061\u304f\u3060\u3055\u3044", L"\uac80\uc0c9\uc5d0 \uc2dc\uac04\uc774 \uc870\uae08 \uac78\ub9bd\ub2c8\ub2e4", L"\u0421\u043a\u0430\u043d\u0438\u0440\u043e\u0432\u0430\u043d\u0438\u0435 \u0437\u0430\u0439\u043c\u0451\u0442 \u043f\u0430\u0443\u0437\u0443..." },
    /* STR_SCAN_PHRASE_3 */
    { L"\u6b63\u5728\u8bfb\u53d6\u5916\u8bbe\u7535\u91cf\u901a\u9053", L"\u6b63\u5728\u8b80\u53d6\u5916\u8a2d\u96fb\u91cf\u901a\u9053", L"Reading battery levels...", L"\u30d0\u30c3\u30c6\u30ea\u30fc\u60c5\u5831\u3092\u8aad\u307f\u53d6\u308a\u4e2d", L"\ubc30\ud130\ub9ac \uc815\ubcf4 \uc77d\ub294 \uc911...", L"\u0427\u0442\u0435\u043d\u0438\u0435 \u0443\u0440\u043e\u0432\u043d\u044f \u0437\u0430\u0440\u044f\u0434\u0430..." },
    /* STR_SCAN_PHRASE_4 */
    { L"\u6b63\u5728\u6821\u9a8c\u591a\u901a\u9053\u65e0\u7ebf\u5916\u8bbe\u4fe1\u53f7", L"\u6b63\u5728\u6821\u9a57\u591a\u901a\u9053\u7121\u7dda\u5916\u8a2d\u8a0a\u865f", L"Verifying wireless channels...", L"\u30ef\u30a4\u30e4\u30ec\u30b9\u4fe1\u53f7\u3092\u78ba\u8a8d\u4e2d...", L"\ubb34\uc120 \ucc44\ub110 \uc2e0\ud638 \ud655\uc778 \uc911...", L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430 \u043a\u0430\u043d\u0430\u043b\u043e\u0432 \u0441\u0432\u044f\u0437\u0438..." },
    /* STR_FOOTER_SCAN_ACTIVE */
    { L"\u6b63\u5728\u5168\u76d8\u626b\u63cf 2.4G / \u84dd\u7259 / HID \u8bbe\u5907", L"\u6b63\u5728\u5168\u9762\u6383\u63cf 2.4G / \u85cd\u7259 / HID \u88dd\u7f6e", L"Scanning 2.4G / Bluetooth / HID", L"2.4G / Bluetooth / HID \u3092\u691c\u7d22\u4e2d", L"2.4G / \ube14\ub8e8\ud22c\uc2a4 / HID \uac80\uc0c9 \uc911", L"\u041f\u043e\u0438\u0441\u043a 2.4G / Bluetooth / HID" },
    /* STR_FOOTER_SCAN_COMPLETE */
    { L"\u626b\u63cf\u5b8c\u6210 \u00b7 \u5373\u5c06\u5448\u73b0\u5b9e\u65f6\u7535\u91cf", L"\u6383\u63cf\u5b8c\u6210 \u00b7 \u5373\u5c07\u986f\u793a\u5373\u6642\u96fb\u91cf", L"Scan complete \u00b7 Showing live battery", L"\u691c\u7d22\u5b8c\u4e86 \u00b7 \u96fb\u6c60\u6b8b\u91cf\u3092\u8868\u793a", L"\uac80\uc0c9 \uc644\ub8cc \u00b7 \ubc30\ud130\ub9ac \ud45c\uc2dc \uc911", L"\u0413\u043e\u0442\u043e\u0432\u043e \u00b7 \u0417\u0430\u0433\u0440\u0443\u0437\u043a\u0430 \u0434\u0430\u043d\u043d\u044b\u0445" },
    /* STR_FOOTER_EMPTY */
    { L"\u652f\u6301 2.4G \u63a5\u6536\u5668 \u00b7 \u84dd\u7259\u5916\u8bbe \u00b7 \u6807\u51c6 HID \u8bbe\u5907", L"\u652f\u63f4 2.4G \u63a5\u6536\u5668 \u00b7 \u85cd\u7259\u5916\u8a2d \u00b7 \u6a19\u6e96 HID \u88dd\u7f6e", L"2.4G Dongle \u00b7 Bluetooth \u00b7 Standard HID", L"2.4G \u00b7 Bluetooth \u00b7 \u6a19\u6e96 HID \u5bfe\u5fdc", L"2.4G \ub3d9\uae00 \u00b7 \ube14\ub8e8\ud22c\uc2a4 \u00b7 \ud45c\uc900 HID", L"2.4G \u00b7 Bluetooth \u00b7 \u0421\u0442\u0430\u043d\u0434\u0430\u0440\u0442\u043d\u044b\u0439 HID" },
    /* STR_FOOTER_PINNED_FMT */
    { L"\u5df2\u56fa\u5b9a %u \u53f0\u5230\u4efb\u52a1\u680f", L"\u5df2\u91d8\u9078 %u \u53f0\u5230\u5de5\u4f5c\u5217", L"%u pinned to taskbar", L"\u30bf\u30b9\u30af\u30d0\u30fc\u306b%u53f0\u56fa\u5b9a\u4e2d", L"\uc791\uc5c5 \ud45c\uc2dc\uc904\uc5d0 %u\ub300 \uace0\uc815\ub428", L"\u0417\u0430\u043a\u0440\u0435\u043f\u043b\u0435\u043d\u043e \u0432 \u0442\u0440\u0435\u0435: %u" },
    /* STR_FOOTER_PIN_HINT */
    { L"\u70b9\u51fb\u8bbe\u5907\u56fa\u5b9a\u5230\u4efb\u52a1\u680f", L"\u9ede\u64ca\u88dd\u7f6e\u91d8\u9078\u5230\u5de5\u4f5c\u5217", L"Click device to pin to tray", L"\u30af\u30ea\u30c3\u30af\u3067\u30bf\u30b9\u30af\u30d0\u30fc\u306b\u56fa\u5b9a", L"\ud074\ub9ad\ud558\uc5ec \uc791\uc5c5 \ud45c\uc2dc\uc904\uc5d0 \uace0\uc815", L"\u041d\u0430\u0436\u043c\u0438\u0442\u0435 \u0434\u043b\u044f \u0437\u0430\u043a\u0440\u0435\u043f\u043b\u0435\u043d\u0438\u044f \u0432 \u0442\u0440\u0435\u0435" },
    /* STR_REFRESH_TIP */
    { L"\u7acb\u5373\u5237\u65b0\u7535\u91cf", L"\u7acb\u5373\u5237\u65b0\u96fb\u91cf", L"Refresh now", L"\u4eca\u3059\u3050\u66f4\u65b0", L"\uc9c0\uae08 \uc0c8\ub85c\uace0\uce68", L"\u041e\u0431\u043d\u043e\u0432\u0438\u0442\u044c" },

    /* STR_TRAY_NO_DEV_TIP */
    { L"VoltPerch \u00b7 \u672a\u68c0\u6d4b\u5230\u65e0\u7ebf\u5916\u8bbe", L"VoltPerch \u00b7 \u672a\u5075\u6e2c\u5230\u7121\u7dda\u5916\u8a2d", L"VoltPerch \u00b7 No wireless devices", L"VoltPerch \u00b7 \u7121\u7dda\u6a5f\u5668\u306a\u3057", L"VoltPerch \u00b7 \ubb34\uc120 \uc7a5\uce58 \uc5c6\uc74c", L"VoltPerch \u00b7 \u041d\u0435\u0442 \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432" },
    /* STR_TRAY_MORE_FMT */
    { L"\n...\u7b49 %u \u53f0", L"\n...\u7b49 %u \u53f0", L"\n...and %u more", L"\n...\u4ed6 %u\u53f0", L"\n...\uc678 %u\ub300", L"\n...\u0438 \u0435\u0449\u0451 %u" },
    /* STR_LOW_BAT_TITLE */
    { L"\u4f4e\u7535\u91cf\u8b66\u544a", L"\u4f4e\u96fb\u91cf\u8b66\u544a", L"Low Battery", L"\u96fb\u6c60\u6b8b\u91cf\u4f4e\u4e0b", L"\ubc30\ud130\ub9ac \ubd80\uc871", L"\u041d\u0438\u0437\u043a\u0438\u0439 \u0437\u0430\u0440\u044f\u0434" },
    /* STR_LOW_BAT_BODY_ONE_FMT */
    { L"%ls \u7535\u91cf\u4ec5\u5269 %d%%\uff0c\u8bf7\u53ca\u65f6\u5145\u7535\u3002", L"%ls \u96fb\u91cf\u50c5\u5269 %d%%\uff0c\u8acb\u53ca\u6642\u5145\u96fb\u3002", L"%ls battery is at %d%%. Please charge soon.", L"%ls \u306e\u6b8b\u91cf\u306f %d%% \u3067\u3059\u3002\u5145\u96fb\u3057\u3066\u304f\u3060\u3055\u3044\u3002", L"%ls \ubc30\ud130\ub9ac\uac00 %d%% \ub0a8\uc558\uc2b5\ub2c8\ub2e4. \ucda9\uc804\ud574 \uc8fc\uc138\uc694.", L"\u0417\u0430\u0440\u044f\u0434 %ls: %d%%. \u041f\u043e\u0440\u0430 \u0437\u0430\u0440\u044f\u0434\u0438\u0442\u044c." },
    /* STR_LOW_BAT_TITLE_MULTI */
    { L"\u591a\u53f0\u5916\u8bbe\u7535\u91cf\u504f\u4f4e", L"\u591a\u53f0\u5916\u8a2d\u96fb\u91cf\u504f\u4f4e", L"Low Battery Alert", L"\u8907\u6570\u30c7\u30d0\u30a4\u30b9\u306e\u6b8b\u91cf\u4f4e\u4e0b", L"\uc5ec\ub7ec \uc7a5\uce58 \ubc30\ud130\ub9ac \ubd80\uc871", L"\u041d\u0438\u0437\u043a\u0438\u0439 \u0437\u0430\u0440\u044f\u0434 \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432" },
    /* STR_LOW_BAT_DEVS_AND_MORE_FMT */
    { L" \u7b49 %u \u53f0\u8bbe\u5907\u7535\u91cf\u4e0d\u8db3\uff0c\u8bf7\u53ca\u65f6\u5145\u7535\u3002", L" \u7b49 %u \u53f0\u88dd\u7f6e\u96fb\u91cf\u4e0d\u8db3\uff0c\u8acb\u53ca\u6642\u5145\u96fb\u3002", L" and %u devices are low on battery.", L" \u4ed6 %u\u53f0\u306e\u6b8b\u91cf\u304c\u4f4e\u4e0b\u3057\u3066\u3044\u307e\u3059\u3002", L" \ub4f1 %u\ub300 \ubc30\ud130\ub9ac\uac00 \ubd80\uc871\ud569\ub2c8\ub2e4.", L" \u0438 \u0435\u0449\u0451 %u \u0443\u0441\u0442\u0440. \u0442\u0440\u0435\u0431\u0443\u044e\u0442 \u0437\u0430\u0440\u044f\u0434\u043a\u0438." },
    /* STR_LOW_BAT_DEVS_LOW_END */
    { L" \u7535\u91cf\u4e0d\u8db3\uff0c\u8bf7\u53ca\u65f6\u5145\u7535\u3002", L" \u96fb\u91cf\u4e0d\u8db3\uff0c\u8acb\u53ca\u6642\u5145\u96fb\u3002", L" battery is low.", L" \u306e\u6b8b\u91cf\u304c\u4f4e\u4e0b\u3057\u3066\u3044\u307e\u3059\u3002", L" \ubc30\ud130\ub9ac\uac00 \ubd80\uc871\ud569\ub2c8\ub2e4.", L" \u2014 \u043d\u0438\u0437\u043a\u0438\u0439 \u0437\u0430\u0440\u044f\u0434." },
    /* STR_GENERIC_PERIPH */
    { L"\u65e0\u7ebf\u5916\u8bbe", L"\u7121\u7dda\u5916\u8a2d", L"Peripheral", L"\u5468\u8fba\u6a5f\u5668", L"\uc8fc\ubcc0\uae30\uae30", L"\u0423\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u043e" },
    /* STR_GENERIC_DEV_SHORT */
    { L"\u5916\u8bbe", L"\u5916\u8a2d", L"Device", L"\u6a5f\u5668", L"\uc7a5\uce58", L"\u0423\u0441\u0442\u0440." },

    /* STR_DEVICE_SETTINGS */
    { L"\u8bbe\u5907\u8bbe\u7f6e", L"\u88dd\u7f6e\u8a2d\u5b9a", L"Device Settings", L"\u30c7\u30d0\u30a4\u30b9\u8a2d\u5b9a", L"\uc7a5\uce58 \uc124\uc815", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u0430" },
    /* STR_DEVICE_NAME */
    { L"\u8bbe\u5907\u540d\u79f0", L"\u88dd\u7f6e\u540d\u7a31", L"Device Name", L"\u30c7\u30d0\u30a4\u30b9\u540d", L"\uc7a5\uce58 \uc774\ub984", L"\u041d\u0430\u0437\u0432\u0430\u043d\u0438\u0435" },
    /* STR_BTN_RENAME */
    { L"\u91cd\u547d\u540d", L"\u91cd\u65b0\u547d\u540d", L"Rename", L"\u540d\u524d\u5909\u66f4", L"\uc774\ub984 \ubcc0\uacbd", L"\u041f\u0435\u0440\u0435\u0438\u043c." },
    /* STR_BTN_CONFIRM */
    { L"\u786e\u8ba4", L"\u78ba\u8a8d", L"Done", L"\u6c7a\u5b9a", L"\ud655\uc778", L"\u0413\u043e\u0442\u043e\u0432\u043e" },
    /* STR_LOW_BAT_ALERT */
    { L"\u4f4e\u7535\u91cf\u8b66\u544a", L"\u4f4e\u96fb\u91cf\u8b66\u544a", L"Low Battery", L"\u4f4e\u96fb\u6c60\u8b66\u544a", L"\ubc30\ud130\ub9ac \uc54c\ub9bc", L"\u0420\u0430\u0437\u0440\u044f\u0434" },
    /* STR_DEVICE_ICON */
    { L"\u8bbe\u5907\u56fe\u6807", L"\u88dd\u7f6e\u5716\u793a", L"Device Icon", L"\u30a2\u30a4\u30b3\u30f3", L"\uc7a5\uce58 \uc544\uc774\ucf58", L"\u0418\u043a\u043e\u043d\u043a\u0430" },
    /* STR_KIND_MOUSE */
    { L"\u9f20\u6807", L"\u6ed1\u9f20", L"Mouse", L"\u30de\u30a6\u30b9", L"\ub9c8\uc6b0\uc2a4", L"\u041c\u044b\u0448\u044c" },
    /* STR_KIND_KEYBOARD */
    { L"\u952e\u76d8", L"\u9375\u76e4", L"Keyboard", L"\u30ad\u30fc\u30dc\u30fc\u30c9", L"\ud0a4\ubcf4\ub4dc", L"\u041a\u043b\u0430\u0432\u0438\u0430\u0442\u0443\u0440\u0430" },
    /* STR_KIND_HEADSET */
    { L"\u5934\u6234\u8033\u673a", L"\u982d\u6234\u8033\u6a5f", L"Headset", L"\u30d8\u30c3\u30c9\u30bb\u30c3\u30c8", L"\ud5e4\ub4dc\uc14b", L"\u0413\u0430\u0440\u043d\u0438\u0442\u0443\u0440\u0430" },
    /* STR_KIND_EARBUDS */
    { L"\u5165\u8033\u8033\u673a", L"\u5165\u8033\u8033\u6a5f", L"Earbuds", L"\u30a4\u30e4\u30db\u30f3", L"\uc774\uc5b4\ubc84\ub4dc", L"\u041d\u0430\u0443\u0448\u043d\u0438\u043a\u0438" },
    /* STR_KIND_GAMEPAD */
    { L"\u6e38\u620f\u624b\u67c4", L"\u904a\u6232\u624b\u628a", L"Gamepad", L"\u30b2\u30fc\u30e0\u30d1\u30c3\u30c9", L"\uac8c\uc784\ud328\ub4dc", L"\u0413\u0435\u0439\u043c\u043f\u0430\u0434" },
    /* STR_KIND_STYLUS */
    { L"\u89e6\u63a7\u7b14", L"\u89f8\u63a7\u7b46", L"Stylus", L"\u30b9\u30bf\u30a4\u30e9\u30b9", L"\uc2a4\ud0c0\uc77c\ub7ec\uc2a4", L"\u0421\u0442\u0438\u043b\u0443\u0441" },
    /* STR_KIND_SPEAKER */
    { L"\u97f3\u7bb1", L"\u5587\u53ed", L"Speaker", L"\u30b9\u30d4\u30fc\u30ab\u30fc", L"\uc2a4\ud53c\ucee4", L"\u041a\u043e\u043b\u043e\u043d\u043a\u0430" },
    /* STR_KIND_AUTO */
    { L"\u81ea\u52a8", L"\u81ea\u52d5", L"Auto", L"\u81ea\u52d5", L"\uc790\ub3d9", L"\u0410\u0432\u0442\u043e" },
    /* STR_DISPLAY_STYLE */
    { L"\u663e\u793a\u6837\u5f0f", L"\u986f\u793a\u6a23\u5f0f", L"Display Style", L"\u30b9\u30bf\u30a4\u30eb", L"\ud45c\uc2dc \uc2a4\ud0c0\uc77c", L"\u0421\u0442\u0438\u043b\u044c" },
    /* STR_DISPLAY_STYLE_GLOBAL */
    { L"\u663e\u793a\u6837\u5f0f\uff08\u5168\u5c40\uff09", L"\u986f\u793a\u6a23\u5f0f\uff08\u5168\u57df\uff09", L"Style (Global)", L"\u30b9\u30bf\u30a4\u30eb\uff08\u5168\u4f53\uff09", L"\uc2a4\ud0c0\uc77c (\uc804\uccb4)", L"\u0421\u0442\u0438\u043b\u044c (\u043e\u0431\u0449\u0438\u0439)" },
    /* STR_TRAY_SIZE */
    { L"\u6258\u76d8\u56fe\u6807\u5927\u5c0f", L"\u5de5\u4f5c\u5217\u5716\u793a\u5927\u5c0f", L"Tray Icon Size", L"\u30c8\u30ec\u30a4\u30b5\u30a4\u30ba", L"\ud2b8\ub808\uc774 \ud06c\uae30", L"\u0420\u0430\u0437\u043c\u0435\u0440 \u0438\u043a\u043e\u043d\u043a\u0438" },
    /* STR_TRAY_SIZE_GLOBAL */
    { L"\u6258\u76d8\u56fe\u6807\u5927\u5c0f\uff08\u5168\u5c40\uff09", L"\u5de5\u4f5c\u5217\u5716\u793a\u5927\u5c0f\uff08\u5168\u57df\uff09", L"Tray Size (Global)", L"\u30b5\u30a4\u30ba\uff08\u5168\u4f53\uff09", L"\ud06c\uae30 (\uc804\uccb4)", L"\u0420\u0430\u0437\u043c\u0435\u0440 (\u043e\u0431\u0449\u0438\u0439)" },
    /* STR_SCALE_XS */
    { L"\u5c0f\u5de7", L"\u5c0f\u5de7", L"Tiny", L"\u6975\u5c0f", L"\ucd5c\uc18c", L"\u041c\u0438\u043d\u0438" },
    /* STR_SCALE_SM */
    { L"\u7d27\u51d1", L"\u7dca\u6e4a", L"Compact", L"\u5c0f", L"\uc791\uac8c", L"\u041a\u043e\u043c\u043f." },
    /* STR_SCALE_MD */
    { L"\u6807\u51c6", L"\u6a19\u6e96", L"Normal", L"\u6a19\u6e96", L"\ud45c\uc900", L"\u041e\u0431\u044b\u0447\u043d." },
    /* STR_SCALE_LG */
    { L"\u5927\u53f7", L"\u5927\u865f", L"Large", L"\u5927", L"\ud06c\uac8c", L"\u041a\u0440\u0443\u043f\u043d." },
    /* STR_SCALE_XL */
    { L"\u8d85\u5927", L"\u8d85\u5927", L"XL", L"\u7279\u5927", L"\ub9e4\uc6b0 \ud07c", L"\u041e\u0447. \u0431." },
    /* STR_SCALE_XXL */
    { L"\u6781\u5927", L"\u6975\u5927", L"Max", L"\u6700\u5927", L"\ucd5c\ub300", L"\u041c\u0430\u043a\u0441." },
    /* STR_DELETE_DEVICE */
    { L"\u5220\u9664\u6b64\u8bbe\u5907", L"\u522a\u9664\u6b64\u88dd\u7f6e", L"Remove Device", L"\u3053\u306e\u30c7\u30d0\u30a4\u30b9\u3092\u524a\u9664", L"\uc774 \uc7a5\uce58 \uc0ad\uc81c", L"\u0423\u0434\u0430\u043b\u0438\u0442\u044c" },
    /* STR_SETTINGS */
    { L"\u8bbe\u7f6e", L"\u8a2d\u5b9a", L"Settings", L"\u8a2d\u5b9a", L"\uc124\uc815", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438" },
    /* STR_GLOBAL_SETTINGS */
    { L"全局设置", L"全域設定", L"Global settings", L"全体設定", L"전체 설정", L"Общие настройки" },
    /* STR_PER_DEVICE */
    { L"单设备自定义", L"個別裝置設定", L"Per device", L"デバイスごと", L"기기별 설정", L"По устройствам" },
    /* STR_TRANSPARENCY */
    { L"透明度", L"透明度", L"Transparency", L"透明度", L"투명도", L"Прозрачность" },
    /* STR_DROP_TRAY */
    { L"移到托盘", L"移到系統匣", L"Move to tray", L"トレイへ移動", L"트레이로 이동", L"В область уведомлений" },
    /* STR_ABOUT_OCTANS */
    { L"\u5173\u4e8e VoltPerch", L"\u95dc\u65bc VoltPerch", L"About VoltPerch", L"VoltPerch \u306b\u3064\u3044\u3066", L"VoltPerch \uc815\ubcf4", L"\u041e \u043f\u0440\u043e\u0433\u0440\u0430\u043c\u043c\u0435" },
    /* STR_QUIT_OCTANS */
    { L"\u9000\u51fa VoltPerch", L"\u9000\u51fa VoltPerch", L"Quit VoltPerch", L"VoltPerch \u3092\u7d42\u4e86", L"VoltPerch \uc885\ub8cc", L"\u0412\u044b\u0439\u0442\u0438" },

    /* STR_SETTINGS_GENERAL */
    { L"\u5e38\u89c4", L"\u4e00\u822c", L"General", L"\u4e00\u822c", L"\uc77c\ubc18", L"\u041e\u0441\u043d\u043e\u0432\u043d\u044b\u0435" },
    /* STR_THEME_MODE */
    { L"\u5916\u89c2\u4e3b\u9898", L"\u5916\u89c0\u4e3b\u984c", L"Appearance", L"\u5916\u89b3\u30c6\u30fc\u30de", L"\ud14c\ub9c8", L"\u0422\u0435\u043c\u0430" },
    /* STR_THEME_AUTO */
    { L"\u81ea\u52a8", L"\u81ea\u52d5", L"Auto", L"\u81ea\u52d5", L"\uc790\ub3d9", L"\u0410\u0432\u0442\u043e" },
    /* STR_THEME_LIGHT */
    { L"\u6d45\u8272", L"\u6dfa\u8272", L"Light", L"\u30e9\u30a4\u30c8", L"\ub77c\uc774\ud2b8", L"\u0421\u0432\u0435\u0442\u043b\u0430\u044f" },
    /* STR_THEME_DARK */
    { L"\u6df1\u8272", L"\u6df1\u8272", L"Dark", L"\u30c0\u30fc\u30af", L"\ub2e4\ud06c", L"\u0422\u0451\u043c\u043d\u0430\u044f" },
    /* STR_AUTOSTART */
    { L"\u5f00\u673a\u81ea\u542f\u52a8", L"\u958b\u6a5f\u81ea\u52d5\u555f\u52d5", L"Launch at startup", L"Windows \u8d77\u52d5\u6642\u306b\u5b9f\u884c", L"\uc2dc\uc791 \uc2dc \uc790\ub3d9 \uc2e4\ud589", L"\u0410\u0432\u0442\u043e\u0437\u0430\u043f\u0443\u0441\u043a" },
    /* STR_AUTOSTART_DESC */
    { L"登录后静默启动到托盘", L"登入後靜默啟動至工作列", L"Start quietly in the tray", L"ログイン時にトレイに常駐", L"로그인 시 트레이에서 시작", L"Запуск в трее при входе" },
    /* STR_TASKBAR_BATTERY */
    { L"\u663e\u793a\u4f4d\u7f6e", L"\u986f\u793a\u4f4d\u7f6e", L"Display location", L"\u8868\u793a\u4f4d\u7f6e", L"\ud45c\uc2dc \uc704\uce58", L"\u0420\u0430\u0441\u043f\u043e\u043b\u043e\u0436\u0435\u043d\u0438\u0435" },
    /* STR_TASKBAR_MONITOR */
    { L"\u663e\u793a\u5c4f\u5e55", L"\u986f\u793a\u87a2\u5e55", L"Taskbar display", L"\u8868\u793a\u30c7\u30a3\u30b9\u30d7\u30ec\u30a4", L"\ud45c\uc2dc \ub514\uc2a4\ud50c\ub808\uc774", L"\u042d\u043a\u0440\u0430\u043d \u043f\u0430\u043d\u0435\u043b\u0438 \u0437\u0430\u0434\u0430\u0447" },
    /* STR_TASKBAR_DISPLAY_FMT */
    { L"\u663e\u793a\u5668 %ls", L"\u986f\u793a\u5668 %ls", L"Display %ls", L"\u30c7\u30a3\u30b9\u30d7\u30ec\u30a4 %ls", L"\ub514\uc2a4\ud50c\ub808\uc774 %ls", L"\u0414\u0438\u0441\u043f\u043b\u0435\u0439 %ls" },
    /* STR_MODE_TRAY / BAR / BOTH */
    { L"仅托盘", L"僅系統匣", L"Tray only", L"トレイのみ", L"트레이만", L"Трей" },
    { L"仅任务栏", L"僅工作列", L"Taskbar", L"タスクバー", L"작업 표시줄", L"Панель" },
    { L"同时显示", L"同時顯示", L"Both", L"両方", L"모두", L"Оба" },
    /* STR_POLL_INTERVAL */
    { L"\u7535\u91cf\u8f6e\u8be2\u95f4\u9694", L"\u96fb\u91cf\u8f2a\u8a62\u9593\u9694", L"Battery polling interval", L"\u30d0\u30c3\u30c6\u30ea\u30fc\u306e\u8aad\u307f\u53d6\u308a\u9593\u9694", L"\ubc30\ud130\ub9ac \ud3f4\ub9c1 \uac04\uaca9", L"\u0418\u043d\u0442\u0435\u0440\u0432\u0430\u043b \u043e\u043f\u0440\u043e\u0441\u0430 \u0431\u0430\u0442\u0430\u0440\u0435\u0438" },
    /* STR_POLL_INTERVAL_FMT */
    { L"%d \u79d2", L"%d \u79d2", L"%d sec", L"%d\u79d2", L"%d\ucd08", L"%d \u0441" },
    /* STR_QUERY_MODE, AUTO, PASSIVE, ACTIVE */
    { L"识别后电量读取", L"識別後電量讀取", L"After detection", L"認識後の読取", L"인식 후 읽기", L"После обнаружения" },
    { L"自动（推荐）", L"自動（建議）", L"Auto (default)", L"自動（推奨）", L"자동 (권장)", L"Авто" },
    { L"仅被动监听", L"僅被動監聽", L"Passive only", L"受信のみ", L"수신만", L"Только приём" },
    { L"仅主动查询", L"僅主動查詢", L"Active only", L"照会のみ", L"요청만", L"Только запрос" },
    /* STR_CAPSULE_ANCHOR / FIRST / BEFORE / AFTER / LAST / CUSTOM */
    { L"任务栏位置", L"工作列位置", L"Taskbar position", L"タスクバー上の位置", L"작업 표시줄 위치", L"Позиция на панели" },
    { L"最左侧", L"最左側", L"Far left", L"左端", L"맨 왼쪽", L"Левый край" },
    { L"图标左侧", L"圖示左側", L"Left of icons", L"アイコンの左", L"아이콘 왼쪽", L"Слева от значков" },
    { L"图标右侧", L"圖示右側", L"Right of icons", L"アイコンの右", L"아이콘 오른쪽", L"Справа от значков" },
    { L"最右侧", L"最右側", L"Far right", L"右端", L"맨 오른쪽", L"Правый край" },
    { L"自定义", L"自訂", L"Custom", L"カスタム", L"직접 지정", L"Вручную" },
    /* STR_NEBULA_INK / FOLLOW_THEME / WHITE */
    { L"Nebula 图标颜色", L"Nebula 圖示顏色", L"Nebula icon color", L"Nebula アイコンの色", L"Nebula 아이콘 색상", L"Цвет значков Nebula" },
    { L"跟随主题", L"跟隨主題", L"Match theme", L"テーマに合わせる", L"테마에 맞춤", L"По теме" },
    { L"白色", L"白色", L"White", L"白", L"흰색", L"Белый" },
    /* STR_AUTO_TASKBAR */
    { L"自动在任务栏显示在线设备", L"自動在工作列顯示線上裝置", L"Auto-show connected devices", L"接続した機器を自動表示", L"연결된 기기 자동 표시", L"Показывать при подключении" },
    /* STR_AUTO_TASKBAR_DEVICE */
    { L"自动显示此设备", L"自動顯示此裝置", L"Auto-show this device", L"この機器を自動表示", L"이 기기 자동 표시", L"Автопоказ устройства" },
    /* STR_HIDE_SLEEPING_CAPSULES */
    { L"休眠时隐藏任务栏图标", L"休眠時隱藏工作列圖示", L"Hide sleeping devices", L"スリープ中は非表示", L"절전 중 아이콘 숨기기", L"Скрывать спящие" },
    /* STR_CAPSULE_NUMBERS */
    { L"显示右侧电量数字", L"顯示右側電量數字", L"Show percentage", L"残量の数値を表示", L"배터리 수치 표시", L"Показать проценты" },
    /* STR_CAPSULE_BOLD */
    { L"加粗电量数字", L"加粗電量數字", L"Bold percentage", L"数値を太字にする", L"수치 굵게 표시", L"Жирные цифры" },
    /* STR_CAPSULE_BG */
    { L"显示胶囊背景", L"顯示膠囊背景", L"Show background", L"背景を表示", L"배경 표시", L"Показать фон" },
    /* STR_CAPSULE_GAP */
    { L"图文间距", L"圖文間距", L"Icon gap", L"表示間隔", L"표시 간격", L"Интервал" },
    /* STR_CAPSULE_RADIUS */
    { L"背景圆角", L"背景圓角", L"Corners", L"角の丸み", L"둥근 모서리", L"Углы" },
    /* STR_SETTINGS_LANGUAGE */
    { L"\u754c\u9762\u8bed\u8a00", L"\u4ecb\u9762\u8a9e\u8a00", L"Language", L"\u8868\u793a\u8a00\u8a9e", L"\ud45c\uc2dc \uc5b8\uc5b4", L"\u042f\u0437\u044b\u043a \u0438\u043d\u0442\u0435\u0440\u0444\u0435\u0439\u0441\u0430" },


    /* STR_RENAME_TITLE */
    { L"\u91cd\u547d\u540d\u8bbe\u5907", L"\u91cd\u65b0\u547d\u540d\u88dd\u7f6e", L"Rename Device", L"\u30c7\u30d0\u30a4\u30b9\u540d\u3092\u5909\u66f4", L"\uc7a5\uce58 \uc774\ub984 \ubcc0\uacbd", L"\u041f\u0435\u0440\u0435\u0438\u043c\u0435\u043d\u043e\u0432\u0430\u0442\u044c" },
    /* STR_RENAME_SUB */
    { L"\u81ea\u5b9a\u4e49\u540d\u79f0\uff08\u6e05\u7a7a\u4fdd\u5b58\u53ef\u6062\u590d\u9ed8\u8ba4\u540d\u79f0\uff09", L"\u81ea\u8a02\u540d\u7a31\uff08\u6e05\u7a7a\u5132\u5b58\u53ef\u6062\u5fa9\u9810\u8a2d\u540d\u7a31\uff09", L"Custom name (clear to restore default)", L"\u4efb\u610f\u306e\u540d\u524d\uff08\u7a7a\u6b04\u3067\u65e2\u5b9a\u540d\u306b\u623b\u3059\uff09", L"\uc0ac\uc6a9\uc790 \uc9c0\uc815 \uc774\ub984 (\ube44\uc6b0\uba74 \uae30\ubcf8\uac12 \ubcf5\uc6d0)", L"\u0421\u0432\u043e\u0451 \u0438\u043c\u044f (\u043f\u0443\u0441\u0442\u043e \u2014 \u0441\u0431\u0440\u043e\u0441\u0438\u0442\u044c)" },
    /* STR_BTN_CANCEL */
    { L"\u53d6\u6d88", L"\u53d6\u6d88", L"Cancel", L"\u30ad\u30e3\u30f3\u30bb\u30eb", L"\ucde8\uc18c", L"\u041e\u0442\u043c\u0435\u043d\u0430" },
    /* STR_BTN_SAVE */
    { L"\u4fdd\u5b58", L"\u5132\u5b58", L"Save", L"\u4fdd\u5b58", L"\uc800\uc7a5", L"\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c" },

};

const wchar_t *Tr(StrId id) {
    uint16_t idx = static_cast<uint16_t>(id);
    if (idx >= static_cast<uint16_t>(STR_COUNT)) return L"";
    uint8_t li = static_cast<uint8_t>(GetState().language);
    if (li >= UI_LANG_COUNT) li = 0;
    return kStrings[idx][li];
}

} /* namespace octans_ui */
