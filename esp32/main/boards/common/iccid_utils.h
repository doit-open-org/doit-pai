#ifndef ICCID_UTILS_H
#define ICCID_UTILS_H

#include <string>

inline std::string NormalizeIccid(std::string iccid) {
    constexpr size_t kMaxIccidLength = 19;
    if (iccid.length() > kMaxIccidLength) {
        iccid.resize(kMaxIccidLength);
    }
    return iccid;
}

#endif // ICCID_UTILS_H
