// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2012 ARM Ltd.
 * Author: Catalin Marinas <catalin.marinas@arm.com>
 */

#include <linux/gfp.h>
#include <linux/cache.h>
#include <linux/dma-map-ops.h>
#include <linux/dma-direct.h>
#include <linux/dma-iommu.h>
#include <linux/err.h>
#include <linux/vmalloc.h>
#include <xen/xen.h>
#include <xen/swiotlb-xen.h>
#include <trace/hooks/iommu.h>

#include <asm/cacheflush.h>
#include <asm/dma-no-linear.h>
#include <asm/set_memory.h>

void arch_sync_dma_for_device(phys_addr_t paddr, size_t size,
		enum dma_data_direction dir)
{
	__dma_map_area(phys_to_virt(paddr), size, dir);
}

void arch_sync_dma_for_cpu(phys_addr_t paddr, size_t size,
		enum dma_data_direction dir)
{
	__dma_unmap_area(phys_to_virt(paddr), size, dir);
}

void arch_dma_prep_coherent(struct page *page, size_t size)
{
	__dma_flush_area(page_address(page), size);
}

static bool dma_linear_present(struct page *page, size_t count, bool present)
{
	size_t i;

	for (i = 0; i < count; i++)
		if (kernel_page_present(page + i) != present)
			return false;
	return true;
}

/*
 * Firmware loaders sometimes require the old arm64 NO_KERNEL_MAPPING
 * contract: exclusive CMA pages with the cached linear alias removed, then
 * explicit Normal-NC mappings while loading. The generic DMA attribute in
 * this kernel only returns a page cookie; it does not remove that alias.
 * Keep this opt-in API separate from ordinary DMA allocation semantics.
 */
struct page *arm64_dma_alloc_no_linear(struct device *dev, size_t size,
		phys_addr_t *phys)
{
	struct page *page;
	phys_addr_t base;
	dma_addr_t dma;
	size_t count = size >> PAGE_SHIFT;
	int ret;

	if (!dev || !phys || !size || !PAGE_ALIGNED(size) || count > INT_MAX)
		return ERR_PTR(-EINVAL);
	if (get_dma_ops(dev) || dev_is_dma_coherent(dev) ||
	    !can_set_direct_map() || is_swiotlb_for_alloc(dev))
		return ERR_PTR(-EOPNOTSUPP);
	if (!dev->dma_mask || !dev->coherent_dma_mask || !dev_get_cma_area(dev))
		return ERR_PTR(-ENODEV);

	page = dma_alloc_from_contiguous(dev, count, get_order(size), false);
	if (!page)
		return ERR_PTR(-ENOMEM);
	base = page_to_phys(page);
	dma = phys_to_dma(dev, base);
	if (dma != base || !dma_capable(dev, dma, size, true) ||
	    dma + size - 1 > dev->coherent_dma_mask) {
		ret = -ERANGE;
		goto release;
	}
	if (!dma_linear_present(page, count, true)) {
		dev_err(dev, "Unexpected absent DMA linear mapping; retaining %pa+%zx\n",
			&base, size);
		return ERR_PTR(-EFAULT);
	}

	vm_unmap_aliases();
	memset(page_address(page), 0, size);
	arch_dma_prep_coherent(page, size);
	mb();
	ret = set_memory_valid((unsigned long)page_address(page), count, 0);
	if (ret || !dma_linear_present(page, count, false)) {
		if (!ret)
			ret = -EFAULT;
		if (set_memory_valid((unsigned long)page_address(page), count, 1) ||
		    !dma_linear_present(page, count, true)) {
			dev_err(dev, "Cannot restore failed DMA allocation; retaining %pa+%zx\n",
				&base, size);
			return ERR_PTR(ret);
		}
		goto release;
	}
	*phys = base;
	dev_info(dev, "PIL DMA %pa+%zx: CMA, cache flushed, linear map removed\n",
		&base, size);
	return page;
release:
	if (!dma_release_from_contiguous(dev, page, count))
		dev_err(dev, "Cannot release failed DMA allocation %pa+%zx\n", &base, size);
	return ERR_PTR(ret);
}
EXPORT_SYMBOL_GPL(arm64_dma_alloc_no_linear);

int arm64_dma_free_no_linear(struct device *dev, struct page *page, size_t size)
{
	size_t count = size >> PAGE_SHIFT;
	int ret;

	if (!dev || !page || !size || !PAGE_ALIGNED(size) || count > INT_MAX)
		return -EINVAL;
	if (!can_set_direct_map())
		return -EOPNOTSUPP;
	/* Drain lazily unmapped Normal-NC aliases before restoring cached PTEs. */
	vm_unmap_aliases();
	ret = set_memory_valid((unsigned long)page_address(page), count, 1);
	if (ret)
		return ret;
	if (!dma_linear_present(page, count, true))
		return -EFAULT;
	return dma_release_from_contiguous(dev, page, count) ? 0 : -EIO;
}
EXPORT_SYMBOL_GPL(arm64_dma_free_no_linear);

#ifdef CONFIG_IOMMU_DMA
void arch_teardown_dma_ops(struct device *dev)
{
	dev->dma_ops = NULL;
}
#endif

void arch_setup_dma_ops(struct device *dev, u64 dma_base, u64 size,
			const struct iommu_ops *iommu, bool coherent)
{
	int cls = cache_line_size_of_cpu();

	WARN_TAINT(!coherent && cls > ARCH_DMA_MINALIGN,
		   TAINT_CPU_OUT_OF_SPEC,
		   "%s %s: ARCH_DMA_MINALIGN smaller than CTR_EL0.CWG (%d < %d)",
		   dev_driver_string(dev), dev_name(dev),
		   ARCH_DMA_MINALIGN, cls);

	dev->dma_coherent = coherent;
	if (iommu) {
		iommu_setup_dma_ops(dev, dma_base, dma_base + size - 1);
		trace_android_rvh_iommu_setup_dma_ops(dev, dma_base, dma_base + size - 1);
	}

#ifdef CONFIG_XEN
	if (xen_swiotlb_detect())
		dev->dma_ops = &xen_swiotlb_dma_ops;
#endif
}
