# Read-only OpenOCD probe (file commands print only through echo/capture) of the C6 USB-Serial/JTAG link (no halt, no reset).
# RAM addresses are from the ELF of C6 app 01ebf12e (build/DeskOS, C6 17063ed):
#   connected 0x4082a5e0 (b), tx_lock 0x4082a5e4, intr_handle 0x4082a5e8,
#   tx_stash_len 0x4082a5ec, rx_queue 0x4082a5f0, tx_ring_buf 0x4082a5f4,
#   s_usb_serial_jtag_conn_status 0x4082a82c (b), xTickCount 0x4082a740,
#   ui::s_sleep_keep 0x40818544. Do not use with another image.
init
echo "== usj regs 0x6000f000..0x6000f068 (EP1 EP1_CONF INT_RAW INT_ST INT_ENA INT_CLR CONF0 TEST JFIFO FRAM IN_EP0..3 OUT_EP0..2 MISC MEM CHIP_RST ...)"
echo [capture "mdw 0x6000f000 27"]
echo "== intmtx usj source 48 -> cpu int"
echo [capture "mdw 0x600100c0 1"]
echo "== plic enable, emip, thresh, pri11"
echo [capture "mdw 0x20001000 1"]
echo [capture "mdw 0x2000100c 1"]
echo [capture "mdw 0x20001090 1"]
echo [capture "mdw 0x2000103c 1"]
echo "== hwcdc connected (byte), then tx_lock intr_handle tx_stash_len rx_queue tx_ring_buf"
echo [capture "mdb 0x4082a5e0 1"]
echo [capture "mdw 0x4082a5e4 5"]
echo "== sof monitor conn_status (byte)"
echo [capture "mdb 0x4082a82c 1"]
echo "== xTickCount twice, 200 ms apart"
echo [capture "mdw 0x4082a740 1"]
sleep 200
echo [capture "mdw 0x4082a740 1"]
echo "== rx_queue Queue_t (uxMessagesWaiting at +56)"
set rxq [lindex [read_memory 0x4082a5f0 32 1] 0]
echo [capture "mdw $rxq 18"]
echo "== tx_ring_buf"
set txr [lindex [read_memory 0x4082a5f4 32 1] 0]
echo [capture "mdw $txr 16"]
echo "== s_sleep_keep"
echo [capture "mdw 0x40818544 1"]
shutdown
