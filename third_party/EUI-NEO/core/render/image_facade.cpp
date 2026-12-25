/* Modified by MsaGen for Windows desktop integration. */
#include "eui/image.h"

#include "core/render/render_backend.h"

namespace eui::image {

GpuDeviceInfo gpuDevice() {
    auto* backend = core::render::activeRenderBackend();
    return backend ? backend->gpuDeviceInfo() : GpuDeviceInfo{};
}

std::shared_ptr<const GpuImage> importGpuImage(GpuImageDescriptor descriptor,
                                              std::shared_ptr<const void> lifetime) {
    auto* backend = core::render::activeRenderBackend();
    auto image = std::make_shared<const GpuImage>(std::move(descriptor), std::move(lifetime));
    return backend && image->valid() && backend->acceptsGpuImage(*image) ? image : nullptr;
}

} // namespace eui::image
