# lwip 绉绘璇存槑

涓轰簡閫傞厤 RT-Thread 缃戝崱璁惧锛孯T-Thread 鍥㈤槦鍩轰簬鍘?[lwip](http://savannah.nongnu.org/Edgi_Health_M55_AI_Monitors/lwip/) 杩涜浜嗕竴浜涗慨鏀癸紝鏈枃妗ｈ褰曚簡鐩稿叧淇敼鍐呭銆?
> 鏈?lwip-2.1.2 鐗堟湰鍩轰簬 [lwip STABLE-2_1_2_RELEASE](https://git.savannah.gnu.org/git/lwip.git) 鐗堟湰绉绘鑰屾潵銆?

| Date | Author | Notes |
| :---- | :---- | :---- |
| 2019-09-02 | MurphyZhao | 澧炲姞 lwip 2.1.2 绉绘璇存槑 |
| 2020-06-18 | xiangxistu | 澧炲姞閮ㄥ垎 lwIP 2.1.2 绉绘璇存槑 |

## 淇敼鍐呭

### src/api

- `src/api/sockets.c` 澧炲姞 `lwip_tryget_socket` 鍑芥暟锛屼綔涓?`tryget_socket` 鍑芥暟鐨勫叏灞€瀹炵幇
- `src/api/sockets.c` 鍦?`alloc_socket` 鍑芥暟涓紝澧炲姞 SAL 绉绘鍑芥暟 `rt_wqueue_init`

```
#ifdef SAL_USING_POSIX
      rt_wqueue_init(&sockets[i].wait_head);
#endif
```

### src/app

- 澧炲姞 `ping/ping.c`锛屼究浜庡湪 finsh/msh 涓娇鐢?ping 鍔熻兘
- 澧炲姞 `tftp/tftp_port.c`锛屼究浜庡湪 finsh/msh 涓娇鐢?tftp_server 鍔熻兘

### src/arch

澧炲姞 `src/arch` 鐩綍锛屽瓨鍌ㄥ鎺?RT-Thread 璁惧妗嗘灦鐨勭Щ妞嶆枃浠讹紝浠?lwip-2.0.2 鐗堟湰涓殑绉绘鏂囦欢淇敼鑰屾潵銆?


浠ュ強鐩稿浜?lwIP2.0.2 鐨勫鍔犱慨鏀瑰唴瀹癸細


* 鍦?`src/arch/sys_arch.c` 涓鍔?MTU 涓?etharp_output 鐨勫垵濮嬪寲

* 鍦?`src/arch/sys_arch.c` 涓鍔犳柊娣诲姞鐨勯偖绠卞嚱鏁?
  瀵归偖绠辨満鍒剁殑鏂板鍔犵殑 sys_mbox_trypost_fromisr 鍑芥暟浜堜互瀹炵幇

* 鍦?`src/arch/sys_arch.c` 涓鍔犳柊娣诲姞鐨勫唴瀛樺爢鍑芥暟

  瀵瑰唴瀛樺爢鐨勬柊澧炲姞鐨?mem_overflow_check_raw 涓?mem_overflow_init_raw 鍑芥暟浜堜互瀹炵幇
  
* 鍦?`src/arch/cc.h` 涓鍔犲 lwIP 浣跨敤鐨勬爣鍑嗛敊璇唬鐮佸畯鐨勫鐞嗭紝涓嶅啀浣跨敤 lwIP 鍐呯疆鐨勯敊璇畯


### src/core

- 鍦?`src/core/dns.c` 鐨?`dns_setserver` 鍑芥暟涓鍔?RT-Thread netdev 鐩稿叧鐨勭Щ妞?- 鍦?`src/core/netif.c` 涓鍔?RT-Thread netdev 鐩稿叧鐨勭Щ妞?
### src/include

- 鍦?`src/include/lwip/priv/sockets_priv.h` 涓鍔?SAL 鐩稿叧鐨勭Щ妞?
    鍦?`lwip_sock` 缁撴瀯浣撲腑澧炲姞 `  rt_wqueue_t wait_head;` 鎴愬憳

- 鍦?`src/include/lwip/prot/ieee.h` 涓鍔?EAPOL, EAP over LAN 鏍囪瘑

- 鍦?`src/include/lwip/init.h` 涓殑鐗堟湰鍙峰悗澧炲姞 `U` 鏍囪瘑

- 鍦?`src/include/lwip/sockets.h` 涓鍔?`LWIP_SOCKET_SELECT`锛岃В鍐冲紑鍚?RT_USING_POSIX 鏃剁殑鍐茬獊

- 鍦?`src/include/lwip/arch.h` 涓慨鏀?`<unistd.h> `涓?`"sys/types.h" `锛岃В鍐崇紪璇戝啿绐?
    骞舵坊鍔?typedef int ssize_t 瀹氫箟锛岃ˉ瓒冲洜 libc 涓?dfs 鏈紑鍚椂 ssize_t 鐨勫畾涔変笉瓒抽棶棰?
- 鍦?`src/include/netif/` 涓鍔?`ethernetif.h`锛岀敤浜庡鎺?RT-Thread 缃戝崱璁惧

### src/netif

- 鍦?`src/netif/` 涓鍔?`ethernetif.c`锛岀敤浜庡鎺?RT-Thread 缃戝崱璁惧
- 鍦?`src/netif/lowpan6.c` 涓鍔?`LWIP_6LOWPAN` 瀹忓畾涔夛紝浠ラ槻姝㈢紪璇戦敊璇?
### src

- 鍦?src 鐩綍涓嬶紝澧炲姞 `src/lwipopts.h`锛岀敤浜?lwip 鍔熻兘瑁佸壀浠ュ強閰嶇疆璁剧疆
- 鍦?src 鐩綍涓嬶紝澧炲姞 `src/lwippools.h`锛岀敤浜庡畾涔?`LWIP_MALLOC_MEMPOOL`

### 鍏跺畠

- 澧炲姞 SConscript 鏂囦欢锛岀敤浜?scons 鏋勫缓
- 澧炲姞 README_RT-THREAD.md 鏂囦欢锛岀敤浜庤褰曠浉瀵瑰師 lwip 婧愮爜鐨勬敼鍔?