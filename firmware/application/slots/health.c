/* Single-threaded OpenAMP polling. Neither core enables data caching here. */
#include "main.h"
#include "handoff.h"
#include "health.h"
#include <openamp/open_amp.h>
#include <openamp/remoteproc_virtio.h>
#include <string.h>

enum { COUNT=16, ALIGNMENT=32, EP7=100, EP4=101 };
#ifdef BOOT_SIM
enum { TIMEOUT_MS=100 };
#else
enum { TIMEOUT_MS=10000 };
#endif
#ifdef CORE_CM7
enum { ROLE=RPMSG_MASTER, LOCAL=EP7, PEER=EP4 };
#else
enum { ROLE=RPMSG_REMOTE, LOCAL=EP4, PEER=EP7 };
#endif
typedef struct {
    struct fw_rsc_vdev vdev;
    struct fw_rsc_vdev_vring rings[2];
} Resource;
_Static_assert(sizeof(Resource)<=RING0-RSC_START, "resource too large");
_Static_assert(2*COUNT*RPMSG_BUFFER_SIZE<=SHARED_START-POOL_START, "pool too small");

static struct metal_io_region io;
static metal_phys_addr_t phys=RSC_START;
static struct rpmsg_virtio_device device;
static struct rpmsg_virtio_shm_pool pool;
static struct rpmsg_endpoint endpoint;
typedef struct { uint32_t sender; Selection boot; } HealthMessage;
static HealthMessage wanted;
static bool received;

void __assert_func(const char *file, int line, const char *fn, const char *expr)
{
    (void)file; (void)line; (void)fn; (void)expr;
    Error_Handler();
}

/* Bound newlib allocations used by libmetal without sharing a heap between CPUs. */
void *_sbrk(ptrdiff_t n)
{
    static uint8_t arena[8192] __attribute__((aligned(8)));
    static size_t used;
    if (n<0 || (size_t)n>sizeof arena-used) return (void *)-1;
    void *p=arena+used;
    used+=n;
    return p;
}

static int notify(void *priv, uint32_t id)
{
    (void)priv;
    (void)id;
    __DMB();
    return 0;
}

static int receive(struct rpmsg_endpoint *ep, void *data, size_t len, uint32_t src, void *priv)
{
    (void)priv;
    /* CubeH7 1.13 passes ept->addr here. Verify the peer in the payload. */
    (void)src;
    if (ep==&endpoint && len==sizeof wanted && !memcmp(data,&wanted,len)) received=true;
    return 0;
}

static bool init_transport(void)
{
    Resource *res=(Resource *)RSC_START;
    if (vring_size(COUNT,ALIGNMENT)>RING1-RING0 ||
        vring_size(COUNT,ALIGNMENT)>POOL_START-RING1) return false;
#ifdef CORE_CM7
    memset(res,0,SHARED_START-RSC_START);
    res->vdev=(struct fw_rsc_vdev){.type=RSC_VDEV,.id=VIRTIO_ID_RPMSG,.num_of_vrings=2};
    for (unsigned i=0;i<2;i++)
        res->rings[i]=(struct fw_rsc_vdev_vring){.da=i ? RING1 : RING0,
                     .align=ALIGNMENT,.num=COUNT,.notifyid=i+1};
    rpmsg_virtio_init_shm_pool(&pool,(void *)POOL_START,SHARED_START-POOL_START);
#else
    uint32_t start=HAL_GetTick();
    while (!handoff.host_up) if (HAL_GetTick()-start>=TIMEOUT_MS) return false;
    __DMB();
#endif
    metal_io_init(&io,res,&phys,SHARED_START-RSC_START,-1U,0,NULL);
    struct virtio_device *v=rproc_virtio_create_vdev(ROLE,0,&res->vdev,&io,NULL,notify,NULL);
    if (!v) return false;
    for (unsigned i=0;i<2;i++) {
        struct fw_rsc_vdev_vring *r=&res->rings[i];
        if (rproc_virtio_init_vring(v,i,r->notifyid,(void *)r->da,&io,r->num,r->align))
            return false;
    }
    if (rpmsg_init_vdev(&device,v,NULL,&io,&pool) ||
        rpmsg_create_ept(&endpoint,&device.rdev,"boot",LOCAL,PEER,receive,NULL))
        return false;
#ifdef CORE_CM7
    __DMB();
    handoff.host_up=1;
#endif
    return true;
}

bool health_exchange(const Selection *s)
{
    wanted=(HealthMessage){PEER,*s};
    const HealthMessage message={LOCAL,*s};
    if (!init_transport()) return false;
#ifdef CORE_CM7
    if (rpmsg_trysend(&endpoint,&message,sizeof message)!=(int)sizeof message) return false;
#endif
    uint32_t start=HAL_GetTick();
    while (!received) {
        if (HAL_GetTick()-start>=TIMEOUT_MS) return false;
        __DMB();
        virtqueue_notification(device.rvq);
    }
#ifdef CORE_CM7
    ++handoff.exchanges;
    return true;
#else
    return rpmsg_trysend(&endpoint,&message,sizeof message)==(int)sizeof message;
#endif
}
