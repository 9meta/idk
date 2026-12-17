#include <stdint.h>

#include "portable_ctl_code.h"

#include "vnc/proto.h"

_Static_assert(sizeof(VNC_REQ) == 32, "VNC_REQ must stay 32 bytes");
_Static_assert(sizeof(VNC_REQ) == VNC_REQ_HEADER_SIZE, "header size macro out of sync");
_Static_assert(VNC_MAX_XFER == 0x1000, "chunk size changed: review clients");
_Static_assert(VNC_MAX_MODULE_CHARS * sizeof(uint16_t) + sizeof(VNC_REQ) <= VNC_MAX_XFER,
               "module name does not fit in one transfer");

_Static_assert(IOCTL_VNC_READ != IOCTL_VNC_WRITE, "duplicate IOCTL");
_Static_assert(IOCTL_VNC_WRITE != IOCTL_VNC_GET_BASE, "duplicate IOCTL");
_Static_assert(IOCTL_VNC_READ != IOCTL_VNC_GET_BASE, "duplicate IOCTL");
_Static_assert((IOCTL_VNC_READ & 0x3u) == METHOD_BUFFERED, "read must be buffered");
_Static_assert((IOCTL_VNC_WRITE & 0x3u) == METHOD_BUFFERED, "write must be buffered");
_Static_assert((IOCTL_VNC_GET_BASE & 0x3u) == METHOD_BUFFERED, "get_base must be buffered");

int main(void) {
    VNC_REQ request;
    request.magic = VNC_MAGIC;
    request.ver = VNC_VER;
    request.pid = 4;
    request.flags = VNC_FLAG_NONE;
    request.addr = 0x1000;
    request.size = 8;

    if (request.magic != VNC_MAGIC) return 1;
    if (request.ver != 1u) return 1;
    if (request.size != 8u) return 1;
    return 0;
}
