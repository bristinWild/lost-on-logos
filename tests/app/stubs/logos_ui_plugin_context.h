#pragma once
// Stand-in for the Logos SDK header: a context whose modules() is real enough.
struct LogosModules;
class LogosUiPluginContext {
public:
  virtual ~LogosUiPluginContext() = default;
  void start(LogosModules *m) { m_modules = m; onContextReady(); }

protected:
  virtual void onContextReady() {}
  LogosModules &modules() { return *m_modules; }

private:
  LogosModules *m_modules = nullptr;
};
