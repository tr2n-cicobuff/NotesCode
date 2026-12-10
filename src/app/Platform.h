#pragma once

#include <QtGlobal>

namespace Platform {

inline constexpr bool isAndroid()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

inline bool compactLayout()
{
    static const bool compact = isAndroid() || qEnvironmentVariableIntValue("NOTESCODE_PHONE") != 0;
    return compact;
}

inline bool remoteRun()
{
    static const bool remote = isAndroid() || qEnvironmentVariableIntValue("NOTESCODE_REMOTE_RUN") != 0;
    return remote;
}

}
