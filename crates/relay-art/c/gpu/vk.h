// The graphics card by Vulkan, as little of it as pictures need: memory, work sent to it, and trees for its rays. No window, and nothing of
// a desktop's. What wgpu 31 did for the Rust besides is done here:
//
//   - The first thing that goes wrong is kept in words (`fault`), and after it nothing more is asked of the card: each call then does
//     nothing, and `vk_well` says no. So a run of calls is looked at once, at its end.
//   - Every buffer is zeroes before its first use, and no larger than the card says one may be.
//   - Between any two steps lies a barrier for all memory: a step sees what those before it wrote.
//   - Work is sent in order and each piece has a number. `vk_wait` waits for one, and no longer than it is told.
//   - What is let go of is kept until the work that may use it is done, and all is given back by `vk_close`.
//
// Not for more than one thread at a time, but for `vk_program`.
#pragma once
#include "file/bytes.h"
#include "other/vulkan_ask.h"

#define VK_ALL(X) \
    X(DestroyInstance) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties2) X(GetPhysicalDeviceFeatures2) X(GetPhysicalDeviceMemoryProperties2) \
    X(GetPhysicalDeviceQueueFamilyProperties) X(EnumerateDeviceExtensionProperties) X(CreateDevice) X(GetDeviceProcAddr)
#define VK_OWN(X) \
    X(DestroyDevice) X(GetDeviceQueue) X(DeviceWaitIdle) X(CreateSemaphore) X(DestroySemaphore) X(WaitSemaphores) X(GetSemaphoreCounterValue) X(QueueSubmit) \
    X(CreateCommandPool) X(DestroyCommandPool) X(ResetCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) \
    X(AllocateMemory) X(FreeMemory) X(MapMemory) X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) X(BindBufferMemory) X(GetBufferDeviceAddress) \
    X(CreateDescriptorSetLayout) X(DestroyDescriptorSetLayout) X(CreateDescriptorPool) X(DestroyDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) \
    X(CreatePipelineLayout) X(DestroyPipelineLayout) X(CreatePipelineCache) X(DestroyPipelineCache) X(GetPipelineCacheData) X(CreateShaderModule) X(DestroyShaderModule) \
    X(CreateComputePipelines) X(DestroyPipeline) X(CmdPipelineBarrier) X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) X(CmdDispatch) X(CmdCopyBuffer) X(CmdFillBuffer) \
    X(CreateAccelerationStructureKHR) X(DestroyAccelerationStructureKHR) X(GetAccelerationStructureBuildSizesKHR) X(GetAccelerationStructureDeviceAddressKHR) X(CmdBuildAccelerationStructuresKHR)

/// Where a buffer's memory is: in which of the large pieces of it, or in one of its own.
typedef struct { uint32_t piece, from, many; } VkSpot;
/// `at`: where it is for the card. `seen`: where the program reads and writes it, for one of those.
typedef struct { VkBuffer it; uint64_t size, at; void *seen; VkSpot spot; } VkRoom;
typedef struct { uint32_t from, many; } VkGap;
LIST(VkGap, VkGaps);
typedef struct { VkDeviceMemory it; uint32_t type; uint64_t size; void *seen; VkGaps gaps; bool own; } VkPiece;
LIST(VkPiece, VkPieces);
/// Something let go of, to be given back once so much of the work is done.
typedef struct { enum { VK_A_ROOM, VK_A_TREE, VK_A_POOL } what; uint64_t after; VkRoom room; VkAccelerationStructureKHR tree; VkDescriptorPool pool; } VkGone;
LIST(VkGone, VkGones);
/// Where what the program sends lies until the card has taken it.
typedef struct { VkRoom room; uint64_t used, after; } VkPost;
LIST(VkPost, VkPosts);
enum { VK_TURNS = 8 };
typedef struct {
    Mem mem;
    void *lib;
    VkInstance all;
    VkDebugUtilsMessengerEXT checker;            // null but with RELAY_ART_GPU_CHECK=1
    VkPhysicalDevice card;
    VkDevice own;
    VkQueue queue;
    uint32_t family;
    char name[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    uint32_t vendor, model;
    VkPhysicalDeviceMemoryProperties memory;
    uint64_t most_room, most_bound, step;        // the largest buffer, the largest one a program reads, and what scratch begins at a multiple of
    uint32_t most_trees, most_faces;
    bool budgets;                                // the driver says how much memory is left
    bool soft;                                   // it is all processor: nobody's desktop waits for it, and it takes its time
    VkSemaphore line;
    uint64_t sent, done;                         // numbers of pieces of work
    struct { VkCommandPool pool; VkCommandBuffer it; uint64_t after; } turn[VK_TURNS];
    int now;                                     // which of them is written to; -1: none
    VkPieces pieces;
    VkPosts posts;
    VkGones gone;
    VkRoom scratch;
    pthread_mutex_t *door;                       // held while work is sent, and `shut`: none may be any more; or null
    const bool *shut;
    bool bad, lost, stuck;                       // it never answered: what it is at must not be taken from under it
    Wrong fault;
#define X(f) PFN_vk##f f;
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    PFN_vkCreateInstance CreateInstance;
    PFN_vkEnumerateInstanceVersion EnumerateInstanceVersion;
    VK_ALL(X) VK_OWN(X)
#undef X
} Vk;

typedef enum { VK_LISTS, VK_TREES, VK_BACK } VkFor;    // what programs read and write; what a tree lies in; what is read by this program

/// Opens the fastest-fitting card there is: one of its own memory that follows rays by itself, the one with the most. `any`: a driver that is
/// all processor too. `start`: null for the system's library, else another way in (the tests'). False: why there is none; nothing is left open.
bool vk_open(Vk *v, bool any, PFN_vkGetInstanceProcAddr start, Wrong *w);
void vk_close(Vk *v);
/// How often Vulkan's own checker found fault since this program began: always 0 without RELAY_ART_GPU_CHECK=1, which turns it on.
uint32_t vk_checked(void);
bool vk_well(const Vk *v);
void vk_fault(Vk *v, const char *how, ...) __attribute__((format(printf, 2, 3)));
/// How much of its own memory the driver lets this program have, other programs' share off, and how much of that it has.
void vk_memory(const Vk *v, uint64_t *whole, uint64_t *used);

VkRoom vk_room(Vk *v, uint64_t bytes, VkFor use);      // zeroes; `it` is null once something went wrong
void vk_let(Vk *v, VkRoom *r);                         // not used any more: gone when the work so far is done

void vk_rest(Vk *v);                                    // waits for all that was sent and gives back what only it used

// ---- work: each is one step after the one before it
void vk_write(Vk *v, const VkRoom *to, uint64_t at, const void *from, uint64_t bytes);
void vk_copy(Vk *v, const VkRoom *from, uint64_t a, const VkRoom *to, uint64_t b, uint64_t bytes);
void vk_clear(Vk *v, const VkRoom *r);
/// The lists a program is given, in the order it numbers them; with a tree that is the second. All of each is there for it.
typedef struct { VkDescriptorPool pool; VkDescriptorSet it; } VkGroup;
VkGroup vk_group(Vk *v, VkDescriptorSetLayout as, const VkRoom *rooms, uint32_t n, const VkAccelerationStructureKHR *tree);
void vk_part(Vk *v, VkGroup *g);                       // as vk_let
/// How the two groups of a program look: so many lists, the second of the first group a tree or not.
VkDescriptorSetLayout vk_layout(Vk *v, uint32_t n, bool tree);
VkPipelineLayout vk_both(Vk *v, VkDescriptorSetLayout a, VkDescriptorSetLayout b);
typedef struct { VkPipelineLayout as; VkDescriptorSet sets[2]; } VkGiven;
void vk_run(Vk *v, VkPipeline p, const VkGiven *g, const uint32_t say[4], const uint32_t groups[3]);
uint64_t vk_send(Vk *v);                               // sends the steps so far; the number of that piece
bool vk_wait(Vk *v, uint64_t piece, double seconds);   // false: something went wrong, or it did not answer in that time, which counts as a fault

// ---- trees
/// Faces in a part of a tree: triangles, by where their points and corners lie, `points` of them; or, with `boxes`, boxes of six floats
/// that lie 32 bytes apart. `solid`: a ray that meets one need not ask.
typedef struct { uint64_t at, corners; uint32_t points, faces; bool boxes, solid; } VkFaces;
typedef struct { VkAccelerationStructureKHR it; VkRoom room; uint64_t at, scratch; uint32_t most; } VkTree;
/// Room for one over so many parts (at most two); or, with no parts, over up to `many` trees.
VkTree vk_tree(Vk *v, const VkFaces *parts, uint32_t n, uint32_t many);
void vk_fell(Vk *v, VkTree *t);                        // as vk_let
/// One of the trees in the tree over all: turned and put by `rows`, called `name`, seen by rays that ask for one of the bits of `mask`.
typedef struct { bool is; float rows[3][4]; uint32_t name; uint8_t mask; uint64_t tree; } VkPut;
LIST(VkPut, VkPuts);
typedef struct { const VkTree *tree; VkFaces parts[2]; uint32_t n; } VkGrow;
void vk_grow(Vk *v, const VkGrow *all, size_t n);      // side by side where there is room for it
void vk_grow_over(Vk *v, const VkTree *t, const VkPuts *puts);

// ---- programs
/// From any thread. NULL: `*what` is what the driver said.
VkPipeline vk_program(const Vk *v, VkPipelineCache cache, VkPipelineLayout as, const uint32_t *words, size_t n, const char *entry, VkResult *what);
const char *vk_words(VkResult r);
