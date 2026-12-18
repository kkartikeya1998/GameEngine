// Compiled into every test program that links engine_test_support. Many tests
// name images that don't exist, on purpose: they check the placeholder, or don't
// care about the picture. SFML reports each on sf::err() ("Failed to load
// image"), which reads like a failure, so its messages are off. ResourceCache's own
// ERROR still goes to the log, and the games don't have this.
#include <ostream>

#include <SFML/System/Err.hpp>

namespace
{
    [[maybe_unused]] const bool quiet = []
    {
        sf::err().rdbuf(nullptr);
        return true;
    }();
}
