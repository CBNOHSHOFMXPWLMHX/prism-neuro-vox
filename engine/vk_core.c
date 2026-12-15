#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "prism_engine.h"

#define VK_CHECK(x) do { VkResult vk_err_ = (x); if (vk_err_ != VK_SUCCESS) { \
    fprintf(stderr, "[FATAL] Vulkan err %d at %s:%d\n", vk_err_, __FILE__, __LINE__); exit(1); } } while (0)

struct hetero_dpm_cfg_uapi {
    uint32_t mode;
    uint32_t target_sclk_mhz;
    uint32_t target_mclk_mhz;
};
#define HETERO_IOCTL_SET_DPM_UAPI     _IOW('B', 0x03, struct hetero_dpm_cfg_uapi)
#define HETERO_IOCTL_ATTACH_HEAD_UAPI _IOW('B', 0x05, uint32_t)

uint32_t prism_vk_find_mem(VkPhysicalDevice pd, uint32_t bits, VkMemoryPropertyFlags req) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & req) == req) return i;
    }
    fprintf(stderr, "[FATAL] No Vulkan memory type matching flags 0x%x\n", req);
    exit(1);
}

void prism_vk_create_buf(VkDevice dev, VkPhysicalDevice pd, VkDeviceSize sz,
                         VkBufferUsageFlags usage, VkMemoryPropertyFlags props,
                         VkBuffer *buf, VkDeviceMemory *mem) {
    VkBufferCreateInfo bci = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = sz, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE
    };
    VK_CHECK(vkCreateBuffer(dev, &bci, NULL, buf));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, *buf, &mr);
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = mr.size,
        .memoryTypeIndex = prism_vk_find_mem(pd, mr.memoryTypeBits, props)
    };
    VK_CHECK(vkAllocateMemory(dev, &mai, NULL, mem));
    VK_CHECK(vkBindBufferMemory(dev, *buf, *mem, 0));
}

VkShaderModule prism_vk_load_spv(VkDevice dev, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "[FATAL] Cannot open shader %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint32_t *code = (uint32_t *)malloc((size_t)sz);
    if (!code || fread(code, 1, (size_t)sz, f) != (size_t)sz) {
        fprintf(stderr, "[FATAL] Read failed %s\n", path);
        exit(1);
    }
    fclose(f);
    VkShaderModuleCreateInfo smci = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = (size_t)sz, .pCode = code
    };
    VkShaderModule sm;
    VK_CHECK(vkCreateShaderModule(dev, &smci, NULL, &sm));
    free(code);
    return sm;
}

int prism_vk_init(PrismVkCtx *vk, int no_ring0) {
    memset(vk, 0, sizeof(*vk));
    vk->hetero_fd = -1;
    vk->no_ring0  = no_ring0;
    if (!no_ring0) {
        vk->hetero_fd = open("/dev/hetero_accel", O_RDWR);
        if (vk->hetero_fd >= 0) {
            uint32_t head_id = 2u;
            struct hetero_dpm_cfg_uapi dpm = { .mode = 1u, .target_sclk_mhz = 1021u, .target_mclk_mhz = 1000u };
            int rc_head = ioctl(vk->hetero_fd, HETERO_IOCTL_ATTACH_HEAD_UAPI, &head_id);
            int rc_dpm  = ioctl(vk->hetero_fd, HETERO_IOCTL_SET_DPM_UAPI, &dpm);
            if (rc_head == 0 || rc_dpm == 0) {
                printf("[RING0] /dev/hetero_accel: CoreShield(Head2/3)=%s | DPM_Lock(1021/1000MHz)=%s\n",
                       (rc_head == 0) ? "OK" : "SKIP", (rc_dpm == 0) ? "OK" : "SKIP");
            }
        }
    }

    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "prism-neuro-v62",
        .apiVersion = VK_API_VERSION_1_2
    };
    VkInstanceCreateInfo ici = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
    VK_CHECK(vkCreateInstance(&ici, NULL, &vk->inst));

    uint32_t devCnt = 0;
    vkEnumeratePhysicalDevices(vk->inst, &devCnt, NULL);
    VkPhysicalDevice devs[8];
    if (devCnt > 8) devCnt = 8;
    vkEnumeratePhysicalDevices(vk->inst, &devCnt, devs);

    vk->pd = devs[0];
    VkPhysicalDeviceProperties props;
    for (uint32_t i = 0; i < devCnt; ++i) {
        vkGetPhysicalDeviceProperties(devs[i], &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU || strstr(props.deviceName, "M360")) {
            vk->pd = devs[i];
            break;
        }
    }
    vkGetPhysicalDeviceProperties(vk->pd, &props);
    vk->tsPeriodNs = (double)props.limits.timestampPeriod;

    VkPhysicalDeviceSubgroupProperties sg_props = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
    };
    VkPhysicalDeviceProperties2 props2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        .pNext = &sg_props,
    };
    vkGetPhysicalDeviceProperties2(vk->pd, &props2);
    vk->sg_size = sg_props.subgroupSize ? sg_props.subgroupSize : 4u;
    vk->sg_min  = vk->sg_size;
    vk->sg_max  = vk->sg_size;
    vk->has_sg_ballot = (sg_props.supportedOperations & VK_SUBGROUP_FEATURE_BALLOT_BIT) ? 1 : 0;

    uint32_t qfCnt = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(vk->pd, &qfCnt, NULL);
    VkQueueFamilyProperties qfps[16];
    if (qfCnt > 16) qfCnt = 16;
    vkGetPhysicalDeviceQueueFamilyProperties(vk->pd, &qfCnt, qfps);
    vk->qf = 0;
    for (uint32_t i = 0; i < qfCnt; ++i) {
        if (qfps[i].queueFlags & VK_QUEUE_COMPUTE_BIT) { vk->qf = i; break; }
    }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = vk->qf, .queueCount = 1, .pQueuePriorities = &prio
    };
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &dqci
    };
    VK_CHECK(vkCreateDevice(vk->pd, &dci, NULL, &vk->dev));
    vkGetDeviceQueue(vk->dev, vk->qf, 0, &vk->queue);

    VkCommandPoolCreateInfo cpinfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = vk->qf
    };
    VK_CHECK(vkCreateCommandPool(vk->dev, &cpinfo, NULL, &vk->cmdPool));
    VkCommandBufferAllocateInfo cbai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = vk->cmdPool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1
    };
    VK_CHECK(vkAllocateCommandBuffers(vk->dev, &cbai, &vk->cmd));

    VkQueryPoolCreateInfo qpci = {
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 16
    };
    VK_CHECK(vkCreateQueryPool(vk->dev, &qpci, NULL, &vk->qpool));

    /* Set 1: Shared I/O Bus */
    VkDeviceSize worldSz     = (VkDeviceSize)PRISM_WORLD_N * sizeof(uint32_t);
    VkDeviceSize worldAttrSz = (VkDeviceSize)PRISM_GRID_N * sizeof(uint32_t);
    VkDeviceSize bodySz      = (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismBodyState);
    VkDeviceSize motorSz     = (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismMotorOut);
    VkDeviceSize ctrlSz      = (VkDeviceSize)PRISM_SWARM_N * sizeof(PrismNeuroCtrl);

    prism_vk_create_buf(vk->dev, vk->pd, worldSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &vk->bufWorld, &vk->memWorld);
    prism_vk_create_buf(vk->dev, vk->pd, worldAttrSz,
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &vk->bufWorldAttr, &vk->memWorldAttr);
    prism_vk_create_buf(vk->dev, vk->pd, bodySz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &vk->bufBody, &vk->memBody);
    prism_vk_create_buf(vk->dev, vk->pd, motorSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &vk->bufMotor, &vk->memMotor);
    prism_vk_create_buf(vk->dev, vk->pd, ctrlSz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &vk->bufCtrl, &vk->memCtrl);

    void *pBody, *pMotor, *pCtrl;
    VK_CHECK(vkMapMemory(vk->dev, vk->memBody,  0, bodySz,  0, &pBody));
    VK_CHECK(vkMapMemory(vk->dev, vk->memMotor, 0, motorSz, 0, &pMotor));
    VK_CHECK(vkMapMemory(vk->dev, vk->memCtrl,  0, ctrlSz,  0, &pCtrl));
    vk->body  = (PrismBodyState *)pBody;
    vk->motor = (PrismMotorOut  *)pMotor;
    vk->ctrl  = (PrismNeuroCtrl *)pCtrl;
    memset(vk->body,  0, bodySz);
    memset(vk->motor, 0, motorSz);
    memset(vk->ctrl,  0, ctrlSz);

    VkDescriptorSetLayoutBinding bnd[5] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}
    };
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 5, .pBindings = bnd
    };
    VK_CHECK(vkCreateDescriptorSetLayout(vk->dev, &dslci, NULL, &vk->dslBus));

    VkDescriptorPoolSize dps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 5 };
    VkDescriptorPoolCreateInfo dpci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &dps
    };
    VK_CHECK(vkCreateDescriptorPool(vk->dev, &dpci, NULL, &vk->dpBus));

    VkDescriptorSetAllocateInfo dsai = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = vk->dpBus, .descriptorSetCount = 1, .pSetLayouts = &vk->dslBus
    };
    VK_CHECK(vkAllocateDescriptorSets(vk->dev, &dsai, &vk->dsBus));

    VkDescriptorBufferInfo bi[5] = {
        { vk->bufWorld,     0, worldSz },
        { vk->bufBody,      0, bodySz },
        { vk->bufMotor,     0, motorSz },
        { vk->bufCtrl,      0, ctrlSz },
        { vk->bufWorldAttr, 0, worldAttrSz }
    };
    VkWriteDescriptorSet wd[5];
    memset(wd, 0, sizeof(wd));
    for (uint32_t i = 0; i < 5; ++i) {
        wd[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wd[i].dstSet = vk->dsBus;
        wd[i].dstBinding = i;
        wd[i].descriptorCount = 1;
        wd[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        wd[i].pBufferInfo = &bi[i];
    }
    vkUpdateDescriptorSets(vk->dev, 5, wd, 0, NULL);

    VkCommandBufferBeginInfo binfo = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    VK_CHECK(vkBeginCommandBuffer(vk->cmd, &binfo));
    vkCmdFillBuffer(vk->cmd, vk->bufWorldAttr, 0, worldAttrSz, 0);
    VK_CHECK(vkEndCommandBuffer(vk->cmd));
    VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &vk->cmd };
    VK_CHECK(vkQueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(vk->queue));

    printf("[PRISM-ENGINE v8.5.1 ABI — PURE CULTURE] GPU: %s (type=%u, SG=%u, ballot=%d, tsPeriod=%.2f ns, ring0=%s)\n",
           props.deviceName, props.deviceType, vk->sg_size, vk->has_sg_ballot, vk->tsPeriodNs,
           vk->no_ring0 ? "OFF" : (vk->hetero_fd >= 0 ? "OK" : "FALLBACK"));
    return 1;
}

void prism_vk_destroy(PrismVkCtx *vk) {
    vkDestroyDescriptorPool(vk->dev, vk->dpBus, NULL);
    vkDestroyDescriptorSetLayout(vk->dev, vk->dslBus, NULL);
    vkUnmapMemory(vk->dev, vk->memBody);
    vkUnmapMemory(vk->dev, vk->memMotor);
    vkUnmapMemory(vk->dev, vk->memCtrl);
    vkDestroyBuffer(vk->dev, vk->bufWorld, NULL);     vkFreeMemory(vk->dev, vk->memWorld, NULL);
    vkDestroyBuffer(vk->dev, vk->bufWorldAttr, NULL); vkFreeMemory(vk->dev, vk->memWorldAttr, NULL);
    vkDestroyBuffer(vk->dev, vk->bufBody,  NULL); vkFreeMemory(vk->dev, vk->memBody,  NULL);
    vkDestroyBuffer(vk->dev, vk->bufMotor, NULL); vkFreeMemory(vk->dev, vk->memMotor, NULL);
    vkDestroyBuffer(vk->dev, vk->bufCtrl,  NULL); vkFreeMemory(vk->dev, vk->memCtrl,  NULL);
    vkDestroyQueryPool(vk->dev, vk->qpool, NULL);
    vkDestroyCommandPool(vk->dev, vk->cmdPool, NULL);
    vkDestroyDevice(vk->dev, NULL);
    vkDestroyInstance(vk->inst, NULL);
    if (vk->hetero_fd >= 0) {
        struct hetero_dpm_cfg_uapi dpm_auto = { .mode = 0u, .target_sclk_mhz = 0u, .target_mclk_mhz = 0u };
        (void)ioctl(vk->hetero_fd, HETERO_IOCTL_SET_DPM_UAPI, &dpm_auto);
        close(vk->hetero_fd);
    }
}
