// Death test: adding to a pool that Registry::each is iterating must hit the
// debug-only ENGINE_ASSERT_DEBUG in ComponentPool and abort (DECISIONS.md D38).
// The check compiles out under NDEBUG, so tests/CMakeLists.txt builds and
// registers this executable only in Debug builds. Same pattern as
// RegistryDeathTest.cpp (D37).
#include <cstdio>
#include <cstdlib>
#include <memory>

#ifdef _WIN32
#include <stdlib.h>
#endif

#include "engine/ecs/Registry.h"
#include "engine/logging/ILogSink.h"
#include "engine/logging/Logger.h"

namespace engine
{
namespace
{
    struct Pos
    {
        int x = 0;
    };

    struct Vel
    {
        int dx = 0;
    };

    // Unbuffered stderr, so the FATAL line is out before std::abort.
    class StderrSink : public ILogSink
    {
    public:
        void write(const LogRecord &record) override
        {
            std::fprintf(stderr, "%.*s\n", static_cast<int>(record.message.size()), record.message.data());
            std::fflush(stderr);
        }
    };
}

int run()
{
#ifdef _WIN32
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    Logger::addSink(std::make_unique<StderrSink>());

    Registry registry;
    for (int i = 0; i < 3; ++i)
    {
        EntityID e = registry.create();
        registry.add<Pos>(e);
        registry.add<Vel>(e);
    }
    EntityID spare = registry.create();

    // Vel is the queried pool that does not drive the walk (Pos is listed
    // first on a tie), so this also checks that every queried pool is guarded.
    std::fprintf(stderr, "adding to a queried pool inside each\n");
    registry.each<Pos, Vel>([&](EntityID, Pos &, Vel &) { registry.add<Vel>(spare); });

    // Only reached if add did not assert: ctest's FAIL_REGULAR_EXPRESSION matches this.
    std::fprintf(stderr, "add inside each returned without asserting\n");
    return 0;
}

} // namespace engine

int main()
{
    return engine::run();
}
