/*
 * Copyright (c) 2016 Jean-Paul Etienne <fractalclone@gmail.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Private kernel definitions
 *
 * This file contains private kernel function/macro definitions and various
 * other definitions for the RISCV processor architecture.
 */

#ifndef ZEPHYR_ARCH_RISCV_INCLUDE_KERNEL_ARCH_FUNC_H_
#define ZEPHYR_ARCH_RISCV_INCLUDE_KERNEL_ARCH_FUNC_H_

#include <kernel_arch_data.h>
#include <pmp.h>

#include <zephyr/platform/hooks.h>

#ifdef CONFIG_CUSTOM_STACK_GUARD
void z_riscv_custom_stack_guard_init(void);
void z_riscv_custom_stack_guard_enable(struct k_thread *thread);
void z_riscv_custom_stack_guard_disable(void);
bool z_riscv_custom_stack_guard_is_fault(struct arch_esf *esf);
#endif /* CONFIG_CUSTOM_STACK_GUARD */

#ifdef __cplusplus
extern "C" {
#endif

#ifndef _ASMLANGUAGE

static ALWAYS_INLINE void arch_kernel_init(void)
{
#if defined(CONFIG_THREAD_LOCAL_STORAGE) && !defined(CONFIG_STACK_CANARIES_TLS_PREPEND)
	__asm__ volatile ("li tp, 0");
#endif
#if defined(CONFIG_SMP) || defined(CONFIG_USERSPACE)
#ifdef CONFIG_RISCV_S_MODE
	csr_write(sscratch, &_kernel.cpus[0]);
#else
	csr_write(mscratch, &_kernel.cpus[0]);
#endif
#endif
#ifdef CONFIG_SMP
	_kernel.cpus[0].arch.hartid = csr_read(mhartid);
	_kernel.cpus[0].arch.online = true;
#endif
#if ((CONFIG_MP_MAX_NUM_CPUS) > 1)
	unsigned int cpu_node_list[] = {
		DT_FOREACH_CHILD_STATUS_OKAY_SEP(DT_PATH(cpus), DT_REG_ADDR, (,))
	};
	unsigned int cpu_num, hart_x;

	for (cpu_num = 1, hart_x = 0; cpu_num < arch_num_cpus(); cpu_num++) {
		if (cpu_node_list[hart_x] == _kernel.cpus[0].arch.hartid) {
			hart_x++;
		}
		_kernel.cpus[cpu_num].arch.hartid = cpu_node_list[hart_x];
		hart_x++;
	}
#endif
#if defined(CONFIG_RISCV_PMP) && !defined(CONFIG_RISCV_S_MODE)
	z_riscv_pmp_init();
#endif
#ifdef CONFIG_CUSTOM_STACK_GUARD
	z_riscv_custom_stack_guard_init();
#endif /* CONFIG_CUSTOM_STACK_GUARD */
	soc_per_core_init_hook();
}

static ALWAYS_INLINE void
arch_switch(void *switch_to, void **switched_from)
{
	extern void z_riscv_switch(struct k_thread *new, struct k_thread *old);
	struct k_thread *new = switch_to;
	struct k_thread *old = CONTAINER_OF(switched_from, struct k_thread,
					    switch_handle);
#ifdef CONFIG_RISCV_ALWAYS_SWITCH_THROUGH_ECALL
	arch_syscall_invoke2((uintptr_t)new, (uintptr_t)old, RV_ECALL_SCHEDULE);
#else
	z_riscv_switch(new, old);
#endif
}

void z_riscv_fatal_error(unsigned int reason,
				       const struct arch_esf *esf);

static inline bool arch_is_in_isr(void)
{
#ifdef CONFIG_SMP
	unsigned int key = arch_irq_lock();
	bool ret = arch_curr_cpu()->nested != 0U;

	arch_irq_unlock(key);
	return ret;
#else
	return _kernel.cpus[0].nested != 0U;
#endif
}

extern FUNC_NORETURN void z_riscv_userspace_enter(k_thread_entry_t user_entry,
						 void *p1, void *p2, void *p3,
						 uint32_t stack_end,
						 uint32_t stack_start);

#ifdef CONFIG_IRQ_OFFLOAD
int z_irq_do_offload(void);
#endif

#ifdef CONFIG_FPU_SHARING
void arch_flush_local_fpu(void);
void arch_flush_fpu_ipi(unsigned int cpu);
#endif

#ifndef CONFIG_MULTITHREADING
extern FUNC_NORETURN void z_riscv_switch_to_main_no_multithreading(
	k_thread_entry_t main_func, void *p1, void *p2, void *p3);

#define ARCH_SWITCH_TO_MAIN_NO_MULTITHREADING \
	z_riscv_switch_to_main_no_multithreading

#endif /* !CONFIG_MULTITHREADING */

#ifdef CONFIG_RISCV_MMU
/* Build the kernel's Sv39 page tables and turn on paging (write satp). Called
 * from z_prep_c() on the primary hart before z_cstart(). */
void z_riscv_mmu_init(void);

/* Walk the live Sv39 tables and return a pointer to the leaf PTE covering va
 * (including a superpage leaf at level 2/1), or NULL if an intermediate level
 * is invalid. Tables are identity-mapped, so the pointer is dereferenceable;
 * a caller that modifies bits must issue sfence.vma itself. */
uint64_t *z_riscv_mmu_pte_lookup(uintptr_t va);

/* Raw mapper (the bare-metal suite's pt_map_page equivalent): create
 * intermediates as needed, then write the leaf at the given level (0 = 4 KB,
 * 1 = 2 MB, 2 = 1 GB) as exactly ppn(pa) | pte_bits. The caller supplies ALL
 * PTE bits (PTE_V/R/W/X/U/A/D from csr.h) -- V=0 entries are constructible on
 * purpose. va/pa must be aligned to the level's span. */
void z_riscv_mmu_map_raw(uintptr_t va, uintptr_t pa, uint64_t pte_bits, int level);

/* Resumable page-fault hook. Register a resolver that, given a page fault's
 * scause/stval, fixes the PTE and returns true to retry the faulting
 * instruction (or false to let it stay fatal). z_riscv_fault() consults it for
 * causes 12/13/15. Default NULL => faults remain fatal as before. */
void z_riscv_mmu_set_fault_fixup(bool (*fn)(unsigned long scause,
					    unsigned long stval));
bool z_riscv_mmu_try_fault_fixup(unsigned long scause, unsigned long stval);
#endif /* CONFIG_RISCV_MMU */

#endif /* _ASMLANGUAGE */

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_ARCH_RISCV_INCLUDE_KERNEL_ARCH_FUNC_H_ */
