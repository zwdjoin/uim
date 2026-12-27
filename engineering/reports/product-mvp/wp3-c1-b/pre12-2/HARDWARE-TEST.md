# nRF52840 双节点验证准备

真实硬件状态为 BLOCKED_EXTERNAL_DEPENDENCY。当前未识别到两块可用开发板，也未执行烧录或 RF 测量。

准备两块 nRF52840 DK、各自的调试及 UART 连接，以及可捕获 IEEE 802.15.4 数据和 ACK 的独立监听设备。使用相同固件版本、信道 26、PAN 0xCAFE，A/B 的短地址分别为 1/2。确保测试环境允许使用该信道，并记录距离、供电、干扰及设备序列号。设备上已有固件可能被烧录覆盖，操作前核对设备归属和内容。

固件来自 tests/platforms/zephyr/c1b_diagnostics/wireless 的 A/B 角色，C1B_PAYLOAD_SIZE 分别取 0、456、1024，Core 帧长度为 56、512、1080 B。启用 ACK、CSMA-CA 和 CCA，禁用 ALOHA。用 C1B_TRACE=ON 收集诊断，OFF 复核时序影响。分别记录 HAL 提交、ACK TX 完成、RX DSN 匹配以及监听器上的帧序列。测试插桩有容量上限，发生 dropped 时不得宣称完整逐帧证据。

先启动双串口采集，再启动 B 并在两秒内启动 A。脚本只读取串口，不烧录设备。示例命令如下。

```sh
python3 tools/capture-uart.py --port-a /dev/cu.usbmodemA --port-b /dev/cu.usbmodemB --output capture-01 --seconds 30
```

每个尺寸至少进行十次独立启动，保留原始 UART、监听器抓包、固件 SHA256、设备序列号和失败结果。56 B 要求双向 Core/UDP 交付。512/1080 B 还需确认 FRAG1、FRAGN、完整重组及双向交付。ACK 要检查发送完成、接收与 DSN 匹配。另记录连续通信及丢 ACK 后恢复、工作队列状态和资源水位。监听器捕获缺失时单独标记该项未验证。
