#pragma once
#include <iostream>
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>

namespace Packr
{
    struct FileEntry
    {
        std::string name;
        // file size must be < std::max(uint32_t)(4gb) = max package size
        uint32_t size;
        uint32_t offset;
    };
    
    struct Header
    {
        uint32_t file_count = 0;
        uint32_t table_offset = 0;
        char signature[4] = "pck";
    };
    
    class VFS
    {
    private:
        std::vector<FileEntry> files;
        Header header;
    public:
        std::string readFile(const std::string &path);
        VFS() = default;
        void pack(const std::string &archive_name, const std::vector<std::string> &files);
        void extract(const std::string &file);
        void list();
    };
}

std::string Packr::VFS::readFile(const std::string &path)
{
    if(!std::filesystem::exists(path))
        throw std::runtime_error("File does not exist.");

    uint32_t size = std::filesystem::file_size(path);
    std::string buffer(size, '\0');

    std::ifstream file(path, std::ios::binary);
    if(!file)
        throw std::runtime_error("Could not load file.");
    file.read(&buffer[0], size);
    std::cout << "Read file successfully" << std::endl;
    return buffer;
}

void Packr::VFS::pack(const std::string &archive_name, const std::vector<std::string> &file_names)
{
    std::ofstream file(archive_name, std::ios::binary);
    if(!file)
        static_assert("Could not load file");
    
    file.exceptions(std::ofstream::failbit | std::ofstream::badbit);

    file.write(header.signature, 3);
    file.write(reinterpret_cast<const char*>(&header.file_count), sizeof(header.file_count)); // reinterpret cast because we want to convert file_count to bytes of type char
    file.write(reinterpret_cast<const char*>(&header.table_offset), sizeof(header.table_offset));

    uint32_t file_count = 0;
    
    for(auto &f : file_names) {
        uint32_t file_offset = file.tellp();
        std::string data = readFile(f);
        file.write(data.c_str(), data.size());

        FileEntry entry;
        entry.name = f;
        entry.size = data.size();
        entry.offset = file_offset;
        this->files.push_back(entry);
        file_count++;
    }

    uint32_t table_offset = file.tellp();

    for(auto &f : this->files) {
        uint16_t nameLen = f.name.size();
        file.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
        file.write(f.name.c_str(), nameLen);
        file.write(reinterpret_cast<const char*>(&f.size), sizeof(f.size));
        file.write(reinterpret_cast<const char*>(&f.offset), sizeof(f.offset));
    }

    header.file_count = file_count;
    header.table_offset = table_offset;
    file.seekp(0, std::ios::beg);
    file.write(header.signature, 3);
    file.write(reinterpret_cast<const char*>(&header.file_count), sizeof(header.file_count));
    file.write(reinterpret_cast<const char*>(&header.table_offset), sizeof(header.table_offset));

    file.close();
    std::cout << "Packed file successfully" << std::endl;
}

// read header file entry data
void Packr::VFS::extract(const std::string &file)
{
    if(!std::filesystem::exists(file))
        throw std::runtime_error("File does not exist.");

    uint32_t size = std::filesystem::file_size(file);

    std::ifstream f(file, std::ios::binary);
    if(!f)
        throw std::runtime_error("Could not load file.");
    
    Header header;
    f.read(header.signature, 3);
    f.read(reinterpret_cast<char*>(&header.file_count), sizeof(header.file_count));
    f.read(reinterpret_cast<char*>(&header.table_offset), sizeof(header.table_offset));

    f.seekg(header.table_offset);

    std::vector<FileEntry> files;

    for(uint32_t i = 0; i < header.file_count; i++) {
        uint16_t nameLen;
        f.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));

        FileEntry entry;
        entry.name.resize(nameLen);
        f.read(&entry.name[0], nameLen);
        f.read(reinterpret_cast<char*>(&entry.size), sizeof(entry.size));
        f.read(reinterpret_cast<char*>(&entry.offset), sizeof(entry.offset));

        files.push_back(entry);
    }

    for(const auto &e : files) {
        f.seekg(e.offset, std::ios::beg);

        std::string buffer(e.size, '\0');
        f.read(&buffer[0], e.size);

        std::ofstream out("extracted/" + e.name, std::ios::binary);
        out.write(buffer.c_str(), e.size);

        std::cout << e.name << " " << e.size << " " << e.offset << std::endl;
    }
}