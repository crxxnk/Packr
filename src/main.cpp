#include "vfs.h"

int main()
{
    Packr::VFS archive;
    archive.pack("output", {"text_sample.txt", "diablo3_pose.obj"});
    archive.extract("output.pck");
    archive.list();

    return 0;
}