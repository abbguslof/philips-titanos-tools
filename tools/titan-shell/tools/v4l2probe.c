/* Read-only V4L2 capability probe: QUERYCAP, ENUM_FMT, G_FMT and control enumeration.
 * It never sets a format or control and never starts streaming. */
#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static void fourcc(unsigned v, char *out) {
    for (int i = 0; i < 4; i++) { unsigned char c = (v >> (8 * i)) & 0xff; out[i] = (c >= 32 && c < 127) ? (char)c : '?'; }
    out[4] = 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    int fd = open(argv[1], O_RDWR | O_NONBLOCK);
    if (fd < 0) { printf("open %s: %s\n", argv[1], strerror(errno)); return 1; }

    struct v4l2_capability cap;
    memset(&cap, 0, sizeof cap);
    if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0)
        printf("driver=%s card=%s bus=%s version=%u.%u.%u caps=0x%08x device_caps=0x%08x\n", cap.driver, cap.card, cap.bus_info,
               cap.version >> 16, (cap.version >> 8) & 0xff, cap.version & 0xff, cap.capabilities, cap.device_caps);
    else
        printf("QUERYCAP: %s\n", strerror(errno));

    static const struct { unsigned type; const char *name; } types[] = {
        { V4L2_BUF_TYPE_VIDEO_OUTPUT, "OUTPUT" }, { V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, "OUTPUT_MPLANE" },
        { V4L2_BUF_TYPE_VIDEO_CAPTURE, "CAPTURE" }, { V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, "CAPTURE_MPLANE" },
    };
    for (unsigned t = 0; t < 4; t++) {
        for (unsigned i = 0; i < 64; i++) {
            struct v4l2_fmtdesc desc;
            memset(&desc, 0, sizeof desc);
            desc.index = i; desc.type = types[t].type;
            if (ioctl(fd, VIDIOC_ENUM_FMT, &desc) != 0) { if (i == 0) printf("%s: no formats (%s)\n", types[t].name, strerror(errno)); break; }
            char cc[5]; fourcc(desc.pixelformat, cc);
            printf("%s format %u: '%s' flags=0x%x %s\n", types[t].name, i, cc, desc.flags, desc.description);
        }
        struct v4l2_format fmt;
        memset(&fmt, 0, sizeof fmt);
        fmt.type = types[t].type;
        if (ioctl(fd, VIDIOC_G_FMT, &fmt) == 0) {
            char cc[5];
            if (t == 1 || t == 3) { fourcc(fmt.fmt.pix_mp.pixelformat, cc); printf("%s current: %ux%u '%s' planes=%u size0=%u\n", types[t].name, fmt.fmt.pix_mp.width, fmt.fmt.pix_mp.height, cc, fmt.fmt.pix_mp.num_planes, fmt.fmt.pix_mp.plane_fmt[0].sizeimage); }
            else { fourcc(fmt.fmt.pix.pixelformat, cc); printf("%s current: %ux%u '%s' size=%u\n", types[t].name, fmt.fmt.pix.width, fmt.fmt.pix.height, cc, fmt.fmt.pix.sizeimage); }
        }
    }

    struct v4l2_query_ext_ctrl q;
    memset(&q, 0, sizeof q);
    q.id = V4L2_CTRL_FLAG_NEXT_CTRL | V4L2_CTRL_FLAG_NEXT_COMPOUND;
    int count = 0;
    while (ioctl(fd, VIDIOC_QUERY_EXT_CTRL, &q) == 0 && count < 400) {
        printf("ctrl 0x%08x type=%u '%s' min=%lld max=%lld step=%llu def=%lld flags=0x%x elem_size=%u elems=%u\n", q.id, q.type, q.name,
               (long long)q.minimum, (long long)q.maximum, (unsigned long long)q.step, (long long)q.default_value, q.flags, q.elem_size, q.elems);
        q.id |= V4L2_CTRL_FLAG_NEXT_CTRL | V4L2_CTRL_FLAG_NEXT_COMPOUND;
        count++;
    }
    printf("controls listed: %d (enumeration ended with: %s)\n", count, strerror(errno));
    close(fd);
    return 0;
}
