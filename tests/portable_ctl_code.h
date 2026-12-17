#ifndef VNC_PORTABLE_CTL_CODE_H
#define VNC_PORTABLE_CTL_CODE_H

#ifndef _WIN32
#include <stdint.h>

#define FILE_DEVICE_UNKNOWN 0x00000022u
#define METHOD_BUFFERED 0u
#define FILE_ANY_ACCESS 0u

#define CTL_CODE(DeviceType, Function, Method, Access) \
    ((((DeviceType)) << 16) | (((Access) & 0x3u) << 14) | \
     (((Function) & 0x0FFFu) << 2) | ((Method) & 0x3u))
#endif

#endif
