#include "vfs.h"

int main()
{
    Packr::VFS archive;
    archive.pack("output", {"text_sample.txt", "diablo3_pose.obj"});
    archive.extract("output.pck");
    archive.list();
    // Packr::FileEntry f = archive.lookup_file_data("output.pck", "diablo3_pose.obj");
    // std::cout << "Name: " << f.name << std::endl;
    // std::cout << "Size: " << f.size << std::endl;
    // std::cout << "Offset: " << f.offset << std::endl;
    // std::cout << "Flags: " << f.flags << std::endl;

    return 0;
}