obj-m += rotdrv.o
KDIR := /lib/modules/$(shell uname -r)/build

all:
	make -C $(KDIR) M=$(PWD) modules GCC_PLUGINS_CFLAGS=
	gcc -Wall -O2 -o rottest rottest.c

clean:
	make -C $(KDIR) M=$(PWD) clean
	rm -f rottest
