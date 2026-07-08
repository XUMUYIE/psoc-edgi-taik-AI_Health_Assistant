# AI Health Assistant and Cloud Vital Signs Monitor

基于 PSOC Edge / Edgi-Talk 的端侧 AI 健康助手与阿里云生命体征监测系统。

## 项目结构

- `Edgi_Health_M33_Backend/`：CM33 健康数据后端，负责传感器采集、RT-Thread 线程和共享内存发布。
- `Edgi_Health_M55_AI_Monitor/`：CM55 前端，负责 LVGL 医疗主题界面、AI 健康助手、WiFi 和云端上传。
- `health_cloud_receiver/`：阿里云 ECS 云端接收与网页看板服务。

## 开源版说明

本仓库是公开发布版，已移除构建产物、运行日志、历史健康数据、个人云服务器地址和上传 token。请在部署前自行配置：

- 板端上传地址：`health_cloud url http://YOUR_SERVER_IP/api/health`
- 上传 token：`health_cloud token <YOUR_TOKEN>`
- 云端网页登录密码：请修改 `health_cloud_receiver/index.html` 中的默认值。

## 构建提示

工程基于 RT-Thread Studio / SCons 环境。第三方 SDK、工具链和大体积构建输出未纳入本仓库，需按开发环境重新安装或从原厂 SDK 获取。

## License

本仓库中作者自写代码以 MIT License 发布。随工程包含的第三方组件仍遵循其各自许可证。
