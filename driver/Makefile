obj-m += sht30_tpse2.o

KDIR := /home/sabrina/VsCode/TPSE_II/pratica05/buildroot/output/build/linux-5.10.168-ti-r81
ARCH := arm
CROSS_COMPILE := /home/sabrina/VsCode/TPSE_II/toolchain/bin/arm-tpse2-linux-musleabihf-

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
