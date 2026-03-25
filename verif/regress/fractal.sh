cd ~/cva6
source env.sh

export DV_SIMULATORS=veri-testharness
# export DV_SIMULATORS=veri-testharness,spike
export DRAMSIM3_EN=1
export DRAMSIM3_INI=/home/thlee/cva6/DRAMsim3/configs/DDR4_8Gb_x8_3200.ini

source verif/regress/install-verilator.sh
source verif/sim/setup-env.sh

cd verif/sim
python3 cva6.py \
  --c_tests ../tests/custom/fractal/fractal.c \
  --iss_yaml cva6.yaml \
  --target cv32a65x \
  --iss=$DV_SIMULATORS \
  --linker=../../config/gen_from_riscv_config/cv32a65x/linker/link.ld \
  --gcc_opts="-O2 -static -mcmodel=medany -fvisibility=hidden -nostdlib -nostartfiles -g ../tests/custom/common/syscalls.c ../tests/custom/common/crt.S -I../tests/custom/env -I../tests/custom/common -lgcc"
cd ../..
