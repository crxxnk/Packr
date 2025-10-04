#include "vfs.h"

int main()
{
    Packr::VFS archive;
    archive.pack("output.txt", {"text_sample.txt", "diablo3_pose.obj"});
    archive.extract("output.txt");

    return 0;
}