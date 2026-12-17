#include "check.hpp"
#include "vnc/offsets.hpp"
#include "vnc/pe.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

#ifndef VNC_FIXTURE_DIR
#error "VNC_FIXTURE_DIR must be defined"
#endif

int main() {

    const auto path = std::filesystem::path(VNC_FIXTURE_DIR) / "synthetic_mapped_pe.bin";
    const auto reader = vnc::FileReader::FromFile(path);
    CHECK_MSG(reader.IsOpen(), path.string());

    vnc::PeInfo info;
    std::string error;
    CHECK(vnc::ReadPeInfo(reader, info, vnc::Layout::Mapped, &error));
    CHECK(info.IsMapped());
    CHECK(!info.sections.empty());

    std::string fingerprint;
    CHECK(vnc::ComputeFingerprint(reader, fingerprint, vnc::Layout::Mapped));
    CHECK(fingerprint.size() == 64);

    vnc::OffsetDocument document;
    document.size_of_image = info.size_of_image;
    document.timestamp = info.timestamp;
    document.fingerprint = fingerprint;
    document.verified = {
        {vnc::OffsetId::FakeDataModel, 0x10},
        {vnc::OffsetId::RealDataModel, 0x18},
        {vnc::OffsetId::VisualEngine, 0x20},
        {vnc::OffsetId::Children, 0x8},
        {vnc::OffsetId::Name, 0x4},
    };

    vnc::OffsetTable table;
    const auto report = vnc::BindOffsets(document, reader, 0, {}, table);
    CHECK_MSG(report.status == vnc::BindStatus::Ok, report.message);
    CHECK(table.Require(vnc::OffsetId::Name) == 4);

    return 0;
}
