#pragma once
namespace akira::log { template<class... Args> void info(const char*, Args&&...) {} }
namespace akira::log { template<class... Args> void warning(const char*, Args&&...) {} }
