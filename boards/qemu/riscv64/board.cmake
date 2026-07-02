# SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
# SPDX-License-Identifier: Apache-2.0

set(SUPPORTED_EMU_PLATFORMS qemu)

set(riscv_isa_extensions)
set(riscv_isa_base)
dt_prop(riscv_isa_extensions PATH "/cpus/cpu@0" PROPERTY "riscv,isa-extensions" REQUIRED)
dt_prop(riscv_isa_base PATH "/cpus/cpu@0" PROPERTY "riscv,isa-base" REQUIRED)

set(qemu_riscv_cpu "${riscv_isa_base}")
foreach(ext IN LISTS riscv_isa_extensions)
  if(ext)
    string(APPEND qemu_riscv_cpu ",${ext}=on")
  endif()
endforeach()

if(CONFIG_RISCV_PMP)
  string(APPEND qemu_riscv_cpu ",pmp=on,u=on")
endif()

if(CONFIG_64BIT)
  set(QEMU_binary_suffix riscv64)
else()
  set(QEMU_binary_suffix riscv32)
endif()

if(CONFIG_RISCV_S_MODE)
  string(APPEND qemu_riscv_cpu ",s=on,u=on,pmp=on,priv_spec=v1.12.0,sv39=on")
endif()

if(CONFIG_RISCV_MMU)
  # The S-mode CPU string above advertises sv39 but not the MMU capability, and
  # QEMU keeps satp read-only-zero (Bare mode) unless mmu=on. The Sv39 MMU
  # feature (CONFIG_RISCV_MMU) needs a writable satp, so add it.
  string(APPEND qemu_riscv_cpu ",mmu=on")
endif()

set(QEMU_CPU_TYPE_${ARCH} "${qemu_riscv_cpu}")

if(CONFIG_INPUT_VIRTIO)
  set(QEMU_VIRTIO_INPUT_FLAGS -device virtio-tablet-device,bus=virtio-mmio-bus.3)
endif()

set(QEMU_FLAGS_${ARCH}
  -machine virt
  -bios none
  -m 256
  -cpu ${qemu_riscv_cpu}
  ${QEMU_VIRTIO_INPUT_FLAGS}
  )

include(${ZEPHYR_BASE}/boards/common/qemu.board.cmake)
