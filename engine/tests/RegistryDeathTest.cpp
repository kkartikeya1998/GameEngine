// Death test: Registry::add on a dead id must hit ENGINE_ASSERT and abort.
// Not a doctest case: ENGINE_ASSERT aborts the process in every build and
// has no handler hook, so tests/CMakeLists.txt runs this executable on its
// own and passes only if the assertion message appears (DECISIONS.md D37).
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

    // Unbuffered stderr, so the FATAL line is out before std::abort.
    class StderrSink : public ILogSink
    {
    public:
        void Write(const LogRecord &record) override
        {
            std::fprintf(stderr, "%.*s\n", static_cast<int>(record.message.size()), record.message.data());
            std::fflush(stderr);
        }
    };
}

int run()
{
#ifdef _WIN32
    // No "abnormal program termination" text or Windows Error Reporting dialog.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    Logger::AddSink(std::make_unique<StderrSink>());

    Registry registry;
    EntityID e = registry.create();
    registry.destroy(e);

    std::fprintf(stderr, "adding to a dead id\n");
    registry.add<Pos>(e);

    // Only reached if add did not assert: ctest's FAIL_REGULAR_EXPRESSION matches this.
    std::fprintf(stderr, "add on a dead id returned without asserting\n");
    return 0;
}

} // namespace engine

int main()
{
    return engine::run();
}
