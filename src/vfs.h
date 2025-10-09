#pragma once
#include <iostream>
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>
#include <bitset>
#include <unordered_map>

//! Use when add encryption, compression, etc.
enum class bit_flags : uint8_t
{
    NONE = 0x00,
    COMPRESSED = 0x02,
    ENCRYPTED = 0x04,
    READ_ONLY = 0x06,
    HIDDEN = 0x08
};

bit_flags operator |(bit_flags f1, bit_flags f2) {
    return static_cast<bit_flags>(static_cast<int>(f1) | static_cast<int>(f2));
}

bit_flags operator &(bit_flags f1, bit_flags f2) {
    return static_cast<bit_flags>(static_cast<int>(f1) & static_cast<int>(f2));
}

std::ostream &operator <<(std::ostream &f, const bit_flags f1) {
    f << std::bitset<8>(static_cast<uint8_t>(f1));
    return f;
}

namespace Packr
{
    struct FileEntry
    {
        std::string name;
        // file size must be < std::max(uint32_t)(4gb) = max package size
        uint32_t size;
        uint32_t offset;
        bit_flags flags;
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
        uint32_t tbo;
    public:
        std::string read_file(const std::string &path);
        VFS() = default;
        void pack(const std::string &archive_name, const std::vector<std::string> &files);
        void extract(const std::string &file);
        void read_archive_data(const std::string &file, Header &out, std::vector<FileEntry> &entries);
        void list();
        void check_pack_errors();
        FileEntry lookup_file_data(std::string packed_file, std::string lookup_file);
    };
}

[[nodiscard]] std::string Packr::VFS::read_file(const std::string &path)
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
    std::ofstream file(archive_name + ".pck", std::ios::binary);
    if(!file)
        static_assert("Could not load file");
    
    file.exceptions(std::ofstream::failbit | std::ofstream::badbit);

    file.write(header.signature, 3);
    file.write(reinterpret_cast<const char*>(&header.file_count), sizeof(header.file_count)); // reinterpret cast because we want to convert file_count to bytes of type char
    file.write(reinterpret_cast<const char*>(&header.table_offset), sizeof(header.table_offset));

    uint32_t file_count = 0;
    
    for(auto &f : file_names) {
        uint32_t file_offset = file.tellp();
        std::string data = read_file(f);
        file.write(data.data(), data.size());

        FileEntry entry;
        entry.name = f;
        entry.size = data.size();
        entry.offset = file_offset;
        entry.flags = bit_flags::NONE;
        this->files.push_back(entry);
        file_count++;
    }

    uint32_t table_offset = file.tellp();

    for(auto &f : this->files) {
        uint16_t nameLen = f.name.size();
        file.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
        file.write(f.name.data(), nameLen);
        file.write(reinterpret_cast<const char*>(&f.size), sizeof(f.size));
        file.write(reinterpret_cast<const char*>(&f.offset), sizeof(f.offset));
        file.write(reinterpret_cast<const char*>(&f.flags), sizeof(f.flags));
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
        f.read(reinterpret_cast<char*>(&entry.flags), sizeof(entry.flags));

        files.push_back(entry);
    }

    for(const auto &e : files) {
        f.seekg(e.offset, std::ios::beg);

        std::string buffer(e.size, '\0');
        f.read(&buffer[0], e.size);

        std::ofstream out("extracted/" + e.name, std::ios::binary);
        out.write(buffer.data(), e.size);

        std::cout << e.name << ": " << e.size << " bytes with offset " << e.offset << std::endl;
    }
}

void Packr::VFS::read_archive_data(const std::string &file, Header &out, std::vector<FileEntry> &entries)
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

    out = header;

    f.seekg(header.table_offset);

    for(uint32_t i = 0; i < header.file_count; i++) {
        uint16_t nameLen;
        f.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));

        FileEntry entry;
        entry.name.resize(nameLen);
        f.read(&entry.name[0], nameLen);
        f.read(reinterpret_cast<char*>(&entry.size), sizeof(entry.size));
        f.read(reinterpret_cast<char*>(&entry.offset), sizeof(entry.offset));
        f.read(reinterpret_cast<char*>(&entry.flags), sizeof(entry.flags));

        entries.push_back(entry);
    }
}

void Packr::VFS::list()
{
    // std::string data = read_file("output.pck");
    // uint32_t file_count;
    // memcpy(&file_count, data.data() + 3, sizeof(file_count));

    // std::cout << "File count: " << file_count << '\n';
    // std::cout << "Table offset: " << tbo << std::endl;

    Header h;
    std::vector<FileEntry> fe;

    read_archive_data("output.pck", h, fe);
    std::cout << "Signature: " << h.signature << std::endl;
    std::cout << "File count: " << h.file_count << std::endl;
    std::cout << "Table offset: " << h.table_offset << std::endl;

    for(auto &f : fe) {
        std::cout << "Name: " << f.name << std::endl;
        std::cout << "Size: " << f.size << std::endl;
        std::cout << "Offset: " << f.offset << std::endl;
        std::cout << "Flags: " << f.flags << std::endl;
    }
}

[[nodiscard]] Packr::FileEntry Packr::VFS::lookup_file_data(std::string packed_file, std::string lookup_file)
{
    Header h;
    std::vector<FileEntry> fe;

    if(!std::filesystem::exists(lookup_file))
        throw std::runtime_error("File does not exist.");

    read_archive_data(packed_file, h, fe);
    std::unordered_map<std::string, Packr::FileEntry> map;

    for(auto &f : fe) {
        map[f.name] = f;
    }

    if(map.find(lookup_file) != map.end())
        return map[lookup_file];
    throw std::runtime_error("Could not find file " + lookup_file + " in " + packed_file);
}
