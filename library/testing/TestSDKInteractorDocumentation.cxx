#include "PseudoUnitTest.h"
#include "TestSDKHelpers.h"

#include <engine.h>
#include <interactor.h>

using mod_t = f3d::interaction_bind_t::ModifierKeys;

constexpr int nGroup = 3;
constexpr int nBindsCamera = 10;
constexpr std::string_view initDoc = "Orthographic Projection";
constexpr std::string_view initVal = "Unset";

int TestSDKInteractorDocumentation([[maybe_unused]] int argc, char* argv[])
{
  const std::string renderingBackend = std::string(argv[4]);
  f3d::engine eng = TestSDKHelpers::CreateOffscreenEngine(renderingBackend);
  f3d::interactor& inter = eng.getInteractor();

  // Avoid testing something that changes often
  const size_t nBinds = inter.getBinds().size();

  PseudoUnitTest test;

  {
    // Test initial state
    test("Initial group size", inter.getBindGroups().size() == nGroup);
    test("Initial nBinds Camera", inter.getBindsForGroup("Camera").size() == nBindsCamera);
    const auto& [doc, val] = inter.getBindingDocumentation({ mod_t::ANY, "5" });
    test("Initial doc and val", doc == initDoc && val == initVal);
  }

  {
    // check exceptions for invalid args
    test.expect<f3d::interactor::does_not_exists_exception>(
      "Initial invalid group", [&]() { std::ignore = inter.getBindsForGroup("Invalid"); });

    test.expect<f3d::interactor::does_not_exists_exception>("Initial invalid bind",
      [&]() { std::ignore = inter.getBindingDocumentation({ mod_t::ANY, "Invalid" }); });
  }

  // Remove all bindings
  for (const std::string& group : inter.getBindGroups())
  {
    for (const f3d::interaction_bind_t& bind : inter.getBindsForGroup(group))
    {
      inter.removeBinding(bind);
    }
  }

  {
    // Test empty state
    test("Empty group size", inter.getBindGroups().size() == 0);
    test("Empty binds size", inter.getBinds().size() == 0);
    // check exceptions for invalid args
    test.expect<f3d::interactor::does_not_exists_exception>(
      "Empty group", [&]() { std::ignore = inter.getBindsForGroup("Camera"); });

    test.expect<f3d::interactor::does_not_exists_exception>("Empty documentation",
      [&]() { std::ignore = inter.getBindingDocumentation({ mod_t::ANY, "5" }); });

    test.expect<f3d::interactor::does_not_exists_exception>(
      "Empty type", [&]() { std::ignore = inter.getBindingType({ mod_t::ANY, "5" }); });
  }

  // Add a dummy binding
  inter.addBinding({ .Bind = { mod_t::ANY, "DummyBind" },
    .Commands = { "DummyCommand" },
    .Group = "DummyGroup",
    .DocCallback = []() -> std::pair<std::string, std::string> {
      return std::pair("DummyDoc", "DummyVal");
    },
    .Type = f3d::interactor::BindingType::CYCLIC });

  {
    // Test dummy binding
    test("Dummy group size", inter.getBindGroups().size() == 1);
    test("Dummy binds size", inter.getBinds().size() == 1);
    test("Dummy nBinds DummyGroup", inter.getBindsForGroup("DummyGroup").size() == 1);
    const auto& [doc, val] = inter.getBindingDocumentation({ mod_t::ANY, "DummyBind" });
    test("Dummy doc and val", doc == "DummyDoc" && val == "DummyVal");
    test("Dummy binding type",
      inter.getBindingType({ mod_t::ANY, "DummyBind" }) == f3d::interactor::BindingType::CYCLIC);
  }

  // Initialize two times
  inter.initBindings();
  inter.initBindings();
  {
    // Test initial state
    test("Initial group size after init", inter.getBindGroups().size() == nGroup);
    test("Initial binds size", inter.getBinds().size() == nBinds);
    test(
      "Initial nBinds Camera after init", inter.getBindsForGroup("Camera").size() == nBindsCamera);
    const auto& [doc, val] = inter.getBindingDocumentation({ mod_t::ANY, "5" });
    test("Initial doc and val after init", doc == initDoc && val == initVal);
  }

  std::string ip = "127.0.0.1";
  inter.addCommand("select_server", [&ip](const std::vector<std::string>& args) {
    if (!args.empty())
    {
      ip = args[0];
    }
  });
  inter.addBinding({ .Bind = { mod_t::NONE, "B" }, .Group = "Server", .DocCallback = [&ip]() {
                      return std::make_pair(std::string("Load from server"), ip);
                    } });
  {
    const auto& [doc, val] = inter.getBindingDocumentation({ mod_t::NONE, "B" });
    test("Server binding initial value", doc == "Load from server" && val == "127.0.0.1");
  }
  inter.triggerCommand("select_server 192.168.0.1");
  {
    const auto& [doc, val] = inter.getBindingDocumentation({ mod_t::NONE, "B" });
    test("Server binding updated value", doc == "Load from server" && val == "192.168.0.1");
  }

  return test.result();
}
