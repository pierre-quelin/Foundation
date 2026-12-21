#include <FoundationVersion.h>
#include <tools/os/thread/Thread.h>

#include <cstring>
#include <iostream>

int main()
{
    std::cout << "Foundation version: " << FOUNDATION_VERSION_STRING << "\n";
    if (std::strlen(foundation::version()) == 0)
    {
        return 1;
    }

    tools::os::thread::Thread worker;
    worker.setName("consumer_test");
    return 0;
}
