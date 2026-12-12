/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ASM_DMA_NO_LINEAR_H
#define __ASM_DMA_NO_LINEAR_H

#include <linux/types.h>

struct device;
struct page;

/* CMA only, identity DMA, no cached linear alias. Returns ERR_PTR on failure. */
struct page *arm64_dma_alloc_no_linear(struct device *dev, size_t size,
		phys_addr_t *phys);
/* All temporary CPU mappings and device accesses must have ended first. */
int arm64_dma_free_no_linear(struct device *dev, struct page *page, size_t size);

#endif
