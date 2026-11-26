#pragma once

class McpServer;
class PovEngine;

/** 注册 self.pov.* 语音工具（12 个）。 */
void RegisterPovMcpTools(McpServer& mcp_server, PovEngine* engine);
