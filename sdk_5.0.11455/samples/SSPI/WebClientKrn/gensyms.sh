#!/bin/sh
nm -g /lib/modules/`uname -r`/kernel/crypto/drvcsp.ko|awk '
	/__crc_/ {
		sub("__crc_","",$3); 
		printf "%s\t%s\tcrypto/drvcsp\tEXPORT_SYMBOL\n", $1,$3;
		next
    } 
	{next}' >Module.symvers
nm -g /lib/modules/`uname -r`/kernel/crypto/ktls_gost.ko|awk '
	/__crc_/ {
		sub("__crc_","",$3); 
		printf "%s\t%s\tcrypto/ktls_gost\tEXPORT_SYMBOL\n", $1,$3;
		next
    } 
	{next}' >>Module.symvers
