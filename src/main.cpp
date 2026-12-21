#include "vkvw/core/Viewer.h"

int main()
{
    vkvw::ViewerConfig config{};
    config.enableValidation = true;

    vkvw::Viewer viewer{config};

    //viewer.AddRenderPass({});

    viewer.Run();

    return 0;
}