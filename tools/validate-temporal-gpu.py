"""Run the embedded portable temporal shader on one headless Vulkan queue.

Requires the Python 'vulkan' package and a Vulkan 1.1 device. Run
`python tools/validate-temporal-gpu.py --device NVIDIA` or omit the optional
device-name filter. VK_INSTANCE_LAYERS can enable Khronos validation.
"""

import argparse
from contextlib import ExitStack
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import vulkan as vk


SOURCE_SIZE, OUTPUT_SIZE = 4, 8
PROBE = (3, 3)
JITTER = (0.25, -0.25)
EXPOSURE = 0.8
CURRENT = (0.375, 0.3125, 0.6875)
PRIOR = (0.5625, 0.34375, 0.71875)
HALF_TOLERANCE = 0.0006
DISPLAY_TOLERANCE = 1
STAGE_COMPUTE = vk.VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
STAGE_TRANSFER = vk.VK_PIPELINE_STAGE_TRANSFER_BIT
COLOR_RANGE = vk.VkImageSubresourceRange(
    aspectMask=vk.VK_IMAGE_ASPECT_COLOR_BIT, levelCount=1, layerCount=1)
COLOR_LAYERS = vk.VkImageSubresourceLayers(
    aspectMask=vk.VK_IMAGE_ASPECT_COLOR_BIT, layerCount=1)


def embedded_shader():
    header = Path(__file__).resolve().parents[1] / "src/vulkan/raytracing/TemporalPresentShader.inc"
    words = [int(token, 16) for token in re.findall(r"0x[0-9a-fA-F]+", header.read_text(encoding="utf-8"))]
    return bytearray(struct.pack(f"<{len(words)}I", *words))


def make_memory(cleanup, device, physical_device, req, flags):
    properties = vk.vkGetPhysicalDeviceMemoryProperties(physical_device)
    memory_type = next(i for i in range(properties.memoryTypeCount)
                       if req.memoryTypeBits & (1 << i)
                       and properties.memoryTypes[i].propertyFlags & flags == flags)
    memory = vk.vkAllocateMemory(device, vk.VkMemoryAllocateInfo(
        allocationSize=req.size, memoryTypeIndex=memory_type), None)
    cleanup.callback(vk.vkFreeMemory, device, memory, None)
    return memory


def create_image(cleanup, device, physical, size, image_format, usage):
    extent = vk.VkExtent3D(width=size, height=size, depth=1)
    with ExitStack() as image_cleanup:
        image = vk.vkCreateImage(device, vk.VkImageCreateInfo(
            imageType=vk.VK_IMAGE_TYPE_2D, format=image_format, extent=extent, mipLevels=1, arrayLayers=1,
            samples=vk.VK_SAMPLE_COUNT_1_BIT, tiling=vk.VK_IMAGE_TILING_OPTIMAL,
            usage=vk.VK_IMAGE_USAGE_STORAGE_BIT | usage, sharingMode=vk.VK_SHARING_MODE_EXCLUSIVE), None)
        image_cleanup.callback(vk.vkDestroyImage, device, image, None)
        req = vk.vkGetImageMemoryRequirements(device, image)
        memory = make_memory(cleanup, device, physical, req, vk.VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
        vk.vkBindImageMemory(device, image, memory, 0)
        cleanup.enter_context(image_cleanup.pop_all())
    view = vk.vkCreateImageView(device, vk.VkImageViewCreateInfo(
        image=image, viewType=vk.VK_IMAGE_VIEW_TYPE_2D, format=image_format, subresourceRange=COLOR_RANGE), None)
    cleanup.callback(vk.vkDestroyImageView, device, view, None)
    return image, view, extent


def image_barrier(image, old_layout, new_layout, source_access, destination_access):
    return vk.VkImageMemoryBarrier(
        srcAccessMask=source_access, dstAccessMask=destination_access, oldLayout=old_layout,
        newLayout=new_layout, srcQueueFamilyIndex=vk.VK_QUEUE_FAMILY_IGNORED,
        dstQueueFamilyIndex=vk.VK_QUEUE_FAMILY_IGNORED, image=image, subresourceRange=COLOR_RANGE)


def image_barriers(command, source_stage, destination_stage, barriers):
    vk.vkCmdPipelineBarrier(command, source_stage, destination_stage, 0, 0, None, 0, None, len(barriers), barriers)


def pack_texels(pixel_format, values):
    return b"".join(struct.pack(pixel_format, *value) for value in values)


class GpuFixture:
    def __init__(self, cleanup, device_search, shader):
        instance = vk.vkCreateInstance(vk.VkInstanceCreateInfo(pApplicationInfo=vk.VkApplicationInfo(
            pApplicationName="Horde Portable Temporal Test", apiVersion=vk.VK_MAKE_VERSION(1, 1, 0))), None)
        cleanup.callback(vk.vkDestroyInstance, instance, None)
        for physical in vk.vkEnumeratePhysicalDevices(instance):
            properties = vk.vkGetPhysicalDeviceProperties(physical)
            if properties.apiVersion < vk.VK_MAKE_VERSION(1, 1, 0) or device_search.lower() not in properties.deviceName.lower():
                continue
            family = next((i for i, q in enumerate(vk.vkGetPhysicalDeviceQueueFamilyProperties(physical))
                           if q.queueCount and q.queueFlags & vk.VK_QUEUE_COMPUTE_BIT), None)
            if family is not None:
                break
        else:
            raise RuntimeError("No Vulkan 1.1 compute device matches the requested name")
        print(f"Adapter: {properties.deviceName} | Driver: 0x{properties.driverVersion:08x}")
        d = self.device = vk.vkCreateDevice(physical, vk.VkDeviceCreateInfo(pQueueCreateInfos=[
            vk.VkDeviceQueueCreateInfo(queueFamilyIndex=family, pQueuePriorities=[1.0])]), None)
        cleanup.callback(vk.vkDestroyDevice, d, None)
        self.queue = vk.vkGetDeviceQueue(d, family, 0)
        pool = vk.vkCreateCommandPool(d, vk.VkCommandPoolCreateInfo(
            flags=vk.VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, queueFamilyIndex=family), None)
        cleanup.callback(vk.vkDestroyCommandPool, d, pool, None)
        self.command = vk.vkAllocateCommandBuffers(d, vk.VkCommandBufferAllocateInfo(
            commandPool=pool, level=vk.VK_COMMAND_BUFFER_LEVEL_PRIMARY, commandBufferCount=1))[0]

        half, depth, rgba8 = vk.VK_FORMAT_R16G16B16A16_SFLOAT, vk.VK_FORMAT_R32_SFLOAT, vk.VK_FORMAT_R8G8B8A8_UNORM
        specs = [(SOURCE_SIZE, half, 8), (SOURCE_SIZE, depth, 4), (SOURCE_SIZE, half, 8),
                 (OUTPUT_SIZE, half, 8), (OUTPUT_SIZE, half, 8), (OUTPUT_SIZE, rgba8, 4)]
        self.images, self.copies = [], []
        byte_count = 0
        for binding, (size, image_format, pixel_size) in enumerate(specs):
            usage = vk.VK_IMAGE_USAGE_TRANSFER_DST_BIT if binding < 4 else vk.VK_IMAGE_USAGE_TRANSFER_SRC_BIT
            image, view, extent = create_image(cleanup, d, physical, size, image_format, usage)
            self.images.append((image, view))
            self.copies.append(vk.VkBufferImageCopy(
                bufferOffset=byte_count, imageSubresource=COLOR_LAYERS, imageExtent=extent))
            byte_count += size * size * pixel_size
        with ExitStack() as buffer_cleanup:
            self.staging = vk.vkCreateBuffer(d, vk.VkBufferCreateInfo(
                size=byte_count, usage=vk.VK_BUFFER_USAGE_TRANSFER_SRC_BIT | vk.VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                sharingMode=vk.VK_SHARING_MODE_EXCLUSIVE), None)
            buffer_cleanup.callback(vk.vkDestroyBuffer, d, self.staging, None)
            self.memory = make_memory(cleanup, d, physical, vk.vkGetBufferMemoryRequirements(d, self.staging),
                                      vk.VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | vk.VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            vk.vkBindBufferMemory(d, self.staging, self.memory, 0)
            cleanup.enter_context(buffer_cleanup.pop_all())
        self.mapped = vk.vkMapMemory(d, self.memory, 0, byte_count, 0)
        cleanup.callback(vk.vkUnmapMemory, d, self.memory)

        storage_type = vk.VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
        bindings = [vk.VkDescriptorSetLayoutBinding(binding=i, descriptorType=storage_type, descriptorCount=1,
                                                     stageFlags=vk.VK_SHADER_STAGE_COMPUTE_BIT) for i in range(6)]
        set_layout = vk.vkCreateDescriptorSetLayout(d, vk.VkDescriptorSetLayoutCreateInfo(pBindings=bindings), None)
        cleanup.callback(vk.vkDestroyDescriptorSetLayout, d, set_layout, None)
        descriptors = vk.vkCreateDescriptorPool(d, vk.VkDescriptorPoolCreateInfo(maxSets=1, pPoolSizes=[
            vk.VkDescriptorPoolSize(type=storage_type, descriptorCount=6)]), None)
        cleanup.callback(vk.vkDestroyDescriptorPool, d, descriptors, None)
        self.descriptor_set = vk.vkAllocateDescriptorSets(d, vk.VkDescriptorSetAllocateInfo(
            descriptorPool=descriptors, pSetLayouts=[set_layout]))[0]
        writes = [vk.VkWriteDescriptorSet(
            dstSet=self.descriptor_set, dstBinding=i, descriptorType=storage_type, pImageInfo=[
                vk.VkDescriptorImageInfo(imageView=view, imageLayout=vk.VK_IMAGE_LAYOUT_GENERAL)])
            for i, (_, view) in enumerate(self.images)]
        vk.vkUpdateDescriptorSets(d, len(writes), writes, 0, None)
        self.layout = vk.vkCreatePipelineLayout(d, vk.VkPipelineLayoutCreateInfo(
            pSetLayouts=[set_layout], pPushConstantRanges=[
                vk.VkPushConstantRange(stageFlags=vk.VK_SHADER_STAGE_COMPUTE_BIT, size=16)]), None)
        cleanup.callback(vk.vkDestroyPipelineLayout, d, self.layout, None)
        module = vk.vkCreateShaderModule(d, vk.VkShaderModuleCreateInfo(codeSize=len(shader), pCode=shader), None)
        cleanup.callback(vk.vkDestroyShaderModule, d, module, None)
        stage = vk.VkPipelineShaderStageCreateInfo(stage=vk.VK_SHADER_STAGE_COMPUTE_BIT, module=module, pName="main")
        self.pipeline = vk.vkCreateComputePipelines(d, vk.VK_NULL_HANDLE, 1, [
            vk.VkComputePipelineCreateInfo(stage=stage, layout=self.layout)], None)[0]
        cleanup.callback(vk.vkDestroyPipeline, d, self.pipeline, None)

    def run(self, radiance, depth, motion, history, flags, jitter=JITTER, exposure=EXPOSURE):
        data = (pack_texels("<4e", radiance) + struct.pack(f"<{SOURCE_SIZE ** 2}f", *depth)
                + pack_texels("<4e", motion) + pack_texels("<4e", history))
        self.mapped[:len(data)] = data
        cb = self.command
        undef, general = vk.VK_IMAGE_LAYOUT_UNDEFINED, vk.VK_IMAGE_LAYOUT_GENERAL
        upload, readback = vk.VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, vk.VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
        vk.vkResetCommandBuffer(cb, 0)
        vk.vkBeginCommandBuffer(cb, vk.VkCommandBufferBeginInfo(flags=vk.VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT))
        inputs = [image for image, _ in self.images[:4]]
        outputs = [image for image, _ in self.images[4:]]
        image_barriers(cb, vk.VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, STAGE_TRANSFER, [
            image_barrier(image, undef, upload, 0, vk.VK_ACCESS_TRANSFER_WRITE_BIT) for image in inputs])
        for image, copy in zip(inputs, self.copies[:4]):
            vk.vkCmdCopyBufferToImage(cb, self.staging, image, upload, 1, [copy])
        image_barriers(cb, STAGE_TRANSFER, STAGE_COMPUTE, [
            image_barrier(image, upload, general, vk.VK_ACCESS_TRANSFER_WRITE_BIT, vk.VK_ACCESS_SHADER_READ_BIT)
            for image in inputs] + [image_barrier(image, undef, general, 0, vk.VK_ACCESS_SHADER_WRITE_BIT)
                                    for image in outputs])
        vk.vkCmdBindPipeline(cb, vk.VK_PIPELINE_BIND_POINT_COMPUTE, self.pipeline)
        vk.vkCmdBindDescriptorSets(cb, vk.VK_PIPELINE_BIND_POINT_COMPUTE, self.layout, 0, 1,
                                   [self.descriptor_set], 0, None)
        controls = vk.ffi.new("char[]", struct.pack("<3fI", *jitter, exposure, flags))
        vk.vkCmdPushConstants(cb, self.layout, vk.VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, controls)
        vk.vkCmdDispatch(cb, 1, 1, 1)
        image_barriers(cb, STAGE_COMPUTE, STAGE_TRANSFER, [
            image_barrier(image, general, readback, vk.VK_ACCESS_SHADER_WRITE_BIT, vk.VK_ACCESS_TRANSFER_READ_BIT)
            for image in outputs])
        for image, copy in zip(outputs, self.copies[4:]):
            vk.vkCmdCopyImageToBuffer(cb, image, readback, self.staging, 1, [copy])
        host = vk.VkMemoryBarrier(srcAccessMask=vk.VK_ACCESS_TRANSFER_WRITE_BIT, dstAccessMask=vk.VK_ACCESS_HOST_READ_BIT)
        vk.vkCmdPipelineBarrier(cb, STAGE_TRANSFER, vk.VK_PIPELINE_STAGE_HOST_BIT, 0, 1, [host], 0, None, 0, None)
        vk.vkEndCommandBuffer(cb)
        vk.vkQueueSubmit(self.queue, 1, [vk.VkSubmitInfo(pCommandBuffers=[cb])], vk.VK_NULL_HANDLE)
        vk.vkQueueWaitIdle(self.queue)
        next_offset, display_offset = (self.copies[i].bufferOffset for i in (4, 5))
        pixel = PROBE[1] * OUTPUT_SIZE + PROBE[0]
        linear = struct.unpack("<4e", self.mapped[next_offset + 8 * pixel:next_offset + 8 * pixel + 8])
        display = self.mapped[display_offset:display_offset + 4 * OUTPUT_SIZE ** 2]
        return linear, display


def tonemap(channel, exposure):
    x = max(channel, 0.0) * exposure
    value = min(1.0, x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14))
    return round(255 * (12.92 * value if value < 0.0031308 else 1.055 * value ** (1 / 2.4) - 0.055))


def blend(current, prior, weight):
    return tuple((1 - weight) * a + weight * b for a, b in zip(current, prior))


def check_case(gpu, name, radiance, depth, motion, history, rgb, flags=0):
    linear, display = gpu.run(radiance, depth, motion, history, flags)
    expected = (*rgb, 2.0)
    pixel = PROBE[1] * OUTPUT_SIZE + PROBE[0]
    actual_color = tuple(display[4 * pixel:4 * pixel + 4])
    encoded = tuple(tonemap(channel, EXPOSURE) for channel in rgb)
    expected_color = (*(encoded[::-1] if flags & 4 else encoded), 255)
    linear_errors = tuple(abs(a - b) for a, b in zip(linear, expected))
    display_error = max(abs(a - b) for a, b in zip(actual_color, expected_color))
    if (any(not error <= HALF_TOLERANCE for error in linear_errors)
            or display_error > DISPLAY_TOLERANCE
            or display[3::4] != bytes([255]) * OUTPUT_SIZE ** 2):
        raise AssertionError(f"{name}: FP16 {linear} expected {expected}, RGBA8 {actual_color} expected {expected_color}")
    print(f"PASS {name}: linear {tuple(round(v, 6) for v in linear)}, RGBA8 {actual_color}, "
          f"FP16 error {max(linear_errors):.6g}, RGBA8 error {display_error}")


def check_portable_resolve(gpu):
    def motion_guide(flow):
        # The jittered reconstruction must choose guide texel (1,2), even
        # though the unjittered current position would round to (1,1).
        guides = [(0.0, 0.0, 1.0, 0.0)] * SOURCE_SIZE ** 2
        guides[2 * SOURCE_SIZE + 1] = flow
        return guides

    radiance = [(0.125 + x * 0.25, 0.125 + y * 0.125, 0.375 + (x + y) * 0.125, 1.0)
                for y in range(SOURCE_SIZE) for x in range(SOURCE_SIZE)]
    depth = [2.0] * SOURCE_SIZE ** 2
    # Sample (3,3) maps to current texel coordinates (1,1.5) with JITTER.
    # Motion (+0.5,-0.5) in source pixels reaches exactly output texel (4,2).
    motion = motion_guide((0.5, -0.5, 0.0, 2.0))
    history = [(0.0, 0.0, 0.0, 8.0)] * OUTPUT_SIZE ** 2
    history[2 * OUTPUT_SIZE + 4] = (*PRIOR, 2.0)
    check_case(gpu, "reset with signed subpixel jitter", radiance, depth, motion, history, CURRENT, flags=1)
    check_case(gpu, "signed XY motion reaches matching history", radiance, depth, motion, history,
               blend(CURRENT, PRIOR, 0.86))
    check_case(gpu, "previous-depth disocclusion", radiance, depth, motion,
               [(0.9, 0.9, 0.9, 8.0)] * OUTPUT_SIZE ** 2, CURRENT)
    moved_depth = motion_guide((0.5, -0.5, 0.0, 4.0))
    moved_history = history.copy()
    moved_history[2 * OUTPUT_SIZE + 4] = (*PRIOR, 4.0)
    check_case(gpu, "predicted previous depth with a changed current depth", radiance, depth, moved_depth,
               moved_history, blend(CURRENT, PRIOR, 0.86))
    check_case(gpu, "current-depth match cannot substitute for previous depth", radiance, depth, moved_depth,
               history, CURRENT)
    split_depth = depth.copy()
    split_depth[1 * SOURCE_SIZE + 1] = 8.0
    check_case(gpu, "current-depth edge excludes unmatched bilinear tap", radiance, split_depth, motion, history,
               (0.375, 0.375, 0.75), flags=1)
    for name, flow in [
        ("fully reactive geometry", (0.5, -0.5, 1.0, 2.0)),
        ("invalid previous geometry depth", (0.5, -0.5, 0.0, 0.0)),
        ("out-of-frame reprojection", (-4.0, 0.0, 0.0, 2.0)),
    ]:
        check_case(gpu, name, radiance, depth, motion_guide(flow), history, CURRENT)
    check_case(gpu, "half-reactive blend", radiance, depth, motion_guide((0.5, -0.5, 0.5, 2.0)),
               history, blend(CURRENT, PRIOR, 0.43))
    # Half-output-pixel translation hits four quarter-weight taps. One tap is occluded.
    fractional_history = history.copy()
    fractional_history[2 * OUTPUT_SIZE + 3] = (0.4375, 0.25, 0.625, 2.0)
    fractional_history[3 * OUTPUT_SIZE + 4] = (0.625, 0.375, 0.75, 2.0)
    prior_mean = tuple((a + b + c) / 3 for a, b, c in zip(PRIOR, (0.4375, 0.25, 0.625), (0.625, 0.375, 0.75)))
    check_case(gpu, "fractional motion with partial history coverage", radiance, depth,
               motion_guide((0.25, -0.25, 0.0, 2.0)), fractional_history,
               blend(CURRENT, prior_mean, 0.86 * 0.75))
    ghost = history.copy()
    ghost[2 * OUTPUT_SIZE + 4] = (20.0, 0.0, 2.0, 2.0)
    clipped = (0.625 + 0.0195, 0.25 - 0.01075, 0.875 + 0.0195)
    check_case(gpu, "neighborhood clipping bounds a bright ghost", radiance, depth, motion, ghost,
               blend(CURRENT, clipped, 0.86))
    tone = (-0.25, 0.0078125, 1.5)
    check_case(gpu, "negative, low, and high HDR channels with BGRA output", [(*tone, 1.0)] * SOURCE_SIZE ** 2,
               depth, motion, history, tone, flags=1 | 4)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", default="", help="Substring of the Vulkan device name")
    parser.add_argument("--glslang", metavar="COMPILER", help="Recompile the GLSL and verify it matches the embedded shader")
    args = parser.parse_args()
    shader = embedded_shader()
    if args.glslang:
        source = Path(__file__).resolve().parents[1] / "shaders/raytracing/temporal_present.comp"
        with tempfile.TemporaryDirectory() as scratch:
            compiled = Path(scratch) / "temporal.spv"
            subprocess.run([args.glslang, "--target-env", "vulkan1.1", str(source), "-o", str(compiled)], check=True)
            if compiled.read_bytes() != shader:
                raise RuntimeError("Compiled temporal shader differs from the embedded game payload")
    print(f"Embedded SPIR-V SHA-256: {hashlib.sha256(shader).hexdigest()}")
    print(f"Numerical tolerances: {HALF_TOLERANCE:g} absolute FP16, {DISPLAY_TOLERANCE} RGBA8 LSB, exact alpha")
    with ExitStack() as cleanup:
        check_portable_resolve(GpuFixture(cleanup, args.device, shader))


if __name__ == "__main__":
    main()
