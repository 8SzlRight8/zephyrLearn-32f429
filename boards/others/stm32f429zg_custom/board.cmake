# Flash / debug runners for the STM32F429ZGT6 custom board.
# The first included runner (OpenOCD + ST-Link) is the default for `west flash`.

board_runner_args(jlink "--device=STM32F429ZG" "--speed=4000")
board_runner_args(stm32cubeprogrammer "--port=swd" "--reset-mode=hw")

include(${ZEPHYR_BASE}/boards/common/openocd-stm32.board.cmake)
include(${ZEPHYR_BASE}/boards/common/stm32cubeprogrammer.board.cmake)
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
