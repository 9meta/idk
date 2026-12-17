#include "check.hpp"
#include "vnc/game/aim.hpp"
#include "vnc/game/resolver.hpp"
#include "vnc/game/rig.hpp"
#include "vnc/game/snapshot.hpp"
#include "vnc/game/trigger.hpp"
#include "vnc/offsets.hpp"
#include "vnc/reader.hpp"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

constexpr std::uint64_t kModule = 0x1000;
constexpr std::uint64_t kFake = 0x2000;
constexpr std::uint64_t kReal = 0x3000;
constexpr std::uint64_t kVisual = 0x4000;
constexpr std::uint64_t kLocal = 0x5000;
constexpr std::uint64_t kLocalCharacter = 0x6000;
constexpr std::uint64_t kLocalRoot = 0x6300;
constexpr std::uint64_t kLocalHead = 0x6500;
constexpr std::uint64_t kLocalHumanoid = 0x6200;
constexpr std::uint64_t kLocalClass = 0x8800;
constexpr std::uint64_t kLocalOriginPrimitive = 0x6400;
constexpr std::uint64_t kHeadPrimitive = 0x6600;
constexpr std::uint64_t kRootName = 0x6800;
constexpr std::uint64_t kCharacterChildArray = 0x6B00;
constexpr std::uint64_t kCharacterClass = 0x6C00;
constexpr std::uint64_t kService = 0x7000;
constexpr std::uint64_t kServiceClass = 0x8E00;
constexpr std::uint64_t kEnemy = 0x8000;
constexpr std::uint64_t kEnemyCharacter = 0x8100;
constexpr std::uint64_t kEnemyRoot = 0x8200;
constexpr std::uint64_t kEnemyPrimitive = 0x8300;
constexpr std::uint64_t kEnemyHumanoid = 0x8400;
constexpr std::uint64_t kDataModel = 0x9000;

template <class T>
void put(std::vector<std::uint8_t>& bytes, std::uint64_t address, T value) {
    std::memcpy(bytes.data() + address, &value, sizeof(value));
}

void put_sso(std::vector<std::uint8_t>& bytes, std::uint64_t object, std::string_view text) {
    put(bytes, object + 16, static_cast<std::uint64_t>(text.size()));
    put(bytes, object + 24, static_cast<std::uint64_t>(15));
    std::memcpy(bytes.data() + object, text.data(), text.size());
}

void put_sso_long(std::vector<std::uint8_t>& bytes, std::uint64_t object,
                  std::string_view text, std::uint64_t scratch) {
    put(bytes, object, scratch);
    put(bytes, object + 16, static_cast<std::uint64_t>(text.size()));
    put(bytes, object + 24, static_cast<std::uint64_t>(64));
    std::memcpy(bytes.data() + scratch, text.data(), text.size());
}

void put_vector(std::vector<std::uint8_t>& bytes, std::uint64_t container,
                std::uint64_t array, std::initializer_list<std::uint64_t> values) {
    put(bytes, container + 8, array);
    put(bytes, container + 16, array + values.size() * 8);
    std::uint64_t index = 0;
    for (const auto value : values) {
        put(bytes, array + index * 8, value);
        ++index;
    }
}

vnc::OffsetTable MakeTable() {
    vnc::OffsetDocument document;
    document.size_of_image = 0x9000;
    document.verified = {
        {vnc::OffsetId::FakeDataModel, 0x10}, {vnc::OffsetId::RealDataModel, 0x20},
        {vnc::OffsetId::VisualEngine, 0x30},  {vnc::OffsetId::Children, 0x08},
        {vnc::OffsetId::Name, 0x40},          {vnc::OffsetId::Parent, 0x68},
        {vnc::OffsetId::ClassDescriptor, 0x30},
        {vnc::OffsetId::LocalPlayer, 0x60},   {vnc::OffsetId::Character, 0x70},
        {vnc::OffsetId::Primitive, 0x78},     {vnc::OffsetId::Position, 0x80},
        {vnc::OffsetId::Humanoid, 0x88},      {vnc::OffsetId::Health, 0x90},
    };
    vnc::OffsetTable table;
    (void)vnc::OffsetTable::Build(document, table, false, nullptr);
    return table;
}

class World {
public:
    World() : bytes_(0xA000, 0) {
        build();
        reader_ = std::make_unique<vnc::FileReader>(bytes_);
    }

    [[nodiscard]] const vnc::IReader& reader() const { return *reader_; }

private:
    void build() {
        put(bytes_, kModule + 0x10, kFake);
        put(bytes_, kFake + 0x20, kReal);
        put(bytes_, kReal + 0x30, kVisual);
        put(bytes_, kVisual + 0x60, kLocal);

        put_sso(bytes_, kLocal + 0x40, "Local");
        put(bytes_, kLocal + 0x30, kLocalClass);
        put_sso(bytes_, kLocalClass + 0x40, "Player");
        put(bytes_, kLocal + 0x70, kLocalCharacter);

        put(bytes_, kLocalCharacter + 0x30, kCharacterClass);
        put_sso(bytes_, kCharacterClass + 0x40, "Model");
        put_vector(bytes_, kLocalCharacter + 0x08, kCharacterChildArray,
                   {kLocalRoot, kLocalHead});
        put(bytes_, kLocalCharacter + 0x78, kLocalOriginPrimitive);
        put(bytes_, kLocalCharacter + 0x88, kLocalHumanoid);
        put(bytes_, kLocalHumanoid + 0x90, 100.0f);
        put(bytes_, kLocalHumanoid + 0x94, 100.0f);

        put_sso_long(bytes_, kLocalRoot + 0x40, "HumanoidRootPart", kRootName);
        put_sso(bytes_, kLocalHead + 0x40, "Head");
        put(bytes_, kLocalRoot + 0x78, kLocalOriginPrimitive);
        put(bytes_, kLocalOriginPrimitive + 0x80, vnc::game::Vector3{0.0f, 0.0f, 0.0f});
        put(bytes_, kLocalHead + 0x78, kHeadPrimitive);
        put(bytes_, kHeadPrimitive + 0x80, vnc::game::Vector3{0.0f, 5.0f, 0.0f});

        put_vector(bytes_, kDataModel + 0x08, 0x9100, {kService});

        put_vector(bytes_, kService + 0x08, 0x7200, {kLocal, kEnemy});

        put_sso(bytes_, kEnemy + 0x40, "Enemy");
        put(bytes_, kEnemy + 0x30, 0x8C00);
        put_sso(bytes_, 0x8C00 + 0x40, "Player");
        put(bytes_, kEnemy + 0x70, kEnemyCharacter);
        put_vector(bytes_, kEnemyCharacter + 0x08, 0x8D00, {kEnemyRoot});
        put(bytes_, kEnemyCharacter + 0x78, kEnemyPrimitive);
        put(bytes_, kEnemyCharacter + 0x88, kEnemyHumanoid);
        put(bytes_, kEnemyHumanoid + 0x90, 50.0f);
        put(bytes_, kEnemyHumanoid + 0x94, 50.0f);
        put_sso_long(bytes_, kEnemyRoot + 0x40, "HumanoidRootPart", 0x8A00);
        put(bytes_, kEnemyRoot + 0x78, kEnemyPrimitive);
        put(bytes_, kEnemyPrimitive + 0x80, vnc::game::Vector3{10.0f, 0.0f, 0.0f});

        put(bytes_, kService + 0x30, kServiceClass);
        put_sso(bytes_, kServiceClass + 0x40, "Players");
        put_sso(bytes_, kService + 0x40, "Players");
    }

    std::vector<std::uint8_t> bytes_;
    std::unique_ptr<vnc::FileReader> reader_;
};

}

int main() {
    const World world;
    const auto table = MakeTable();
    const vnc::game::DataModelResolver resolver(table, world.reader(), kModule);

    CHECK(resolver.usable());
    CHECK(!vnc::game::DataModelResolver(table, world.reader(), 0).usable());

    const auto fake = resolver.fake_data_model();
    CHECK(fake && fake->address == kFake);
    const auto real = resolver.real_data_model();
    CHECK(real && real->address == kReal);
    const auto visual = resolver.visual_engine();
    CHECK(visual && visual->address == kVisual);
    CHECK(resolver.visual_engine().has_value());

    const auto local = resolver.local_player(*visual);
    CHECK(local && local->address == kLocal);
    CHECK(resolver.name(*local).value() == "Local");

    const auto character = resolver.character(*local);
    CHECK(character && character->address == kLocalCharacter);
    CHECK(resolver.class_name(*character).value() == "Model");

    const auto children = resolver.children(*character);
    CHECK(children.values.size() == 2);
    CHECK(!children.truncated);

    const auto root = resolver.child_by_name(*character, "HumanoidRootPart");
    CHECK(root && root->address == kLocalRoot);
    const auto head = resolver.child_by_name(*character, "Head");
    CHECK(head && head->address == kLocalHead);
    CHECK(!resolver.child_by_name(*character, "Nope").has_value());

    const auto primitive = resolver.primitive(*root);
    CHECK(primitive);
    CHECK(resolver.position(*primitive)->y == 0.0f);

    const vnc::game::RigReader rig_reader(resolver);
    const auto local_rig = rig_reader.read(*character);
    CHECK(local_rig);
    CHECK(local_rig->health == 100.0f);
    CHECK(local_rig->max_health == 100.0f);
    CHECK(local_rig->root_part.address == kLocalRoot);
    CHECK(local_rig->head.address == kLocalHead);
    CHECK(local_rig->alive());

    const auto service = resolver.child_by_name(vnc::game::InstanceRef{kDataModel}, "Players");
    CHECK(service && service->address == kService);

    const vnc::game::PlayerSnapshotter snapshots(resolver);
    CHECK(snapshots.players_service(vnc::game::InstanceRef{kDataModel})->address == kService);

    const auto players = snapshots.capture(vnc::game::InstanceRef{kService}, *local);
    CHECK(players.size() == 1);
    CHECK(players.front().name == "Enemy");
    CHECK(players.front().distance == 10.0f);
    CHECK(!players.front().local);
    CHECK(players.front().rig.alive());

    vnc::game::SnapshotOptions include_local;
    include_local.include_local = true;
    CHECK(snapshots.capture(vnc::game::InstanceRef{kService}, *local, include_local).size() == 2);

    vnc::game::SnapshotOptions short_range;
    short_range.max_distance = 5.0f;
    CHECK(snapshots.capture(vnc::game::InstanceRef{kService}, *local, short_range).empty());

    const std::vector<vnc::game::AimCandidate> candidates = {
        {{110.0f, 100.0f}, 20.0f, true},
        {{104.0f, 100.0f}, 10.0f, false},
        {{200.0f, 100.0f}, 30.0f, true},
    };
    const vnc::game::Point2 center{100.0f, 100.0f};

    vnc::game::AimOptions aim;
    aim.fov_radius = 12.0f;
    const auto pick = vnc::game::pick_aim_target(candidates, center, aim);
    CHECK(pick && pick->index == 1);

    vnc::game::AimOptions visible_only;
    visible_only.require_visible = true;
    CHECK(vnc::game::pick_aim_target(candidates, center, visible_only)->index == 0);

    vnc::game::AimOptions distance_gate;
    distance_gate.max_distance = 15.0f;
    CHECK(vnc::game::pick_aim_target(candidates, center, distance_gate)->index == 1);

    vnc::game::AimOptions far_fov;
    far_fov.fov_radius = 3.0f;
    CHECK(!vnc::game::pick_aim_target(candidates, center, far_fov).has_value());

    CHECK(vnc::game::smoothing_alpha(0.016f, 0.0f) > 0.0f);
    CHECK(vnc::game::smoothing_alpha(0.016f, 0.95f) < 0.10f);
    CHECK(vnc::game::smoothing_alpha(1.0f, 0.0f) == 1.0f);
    const auto moved = vnc::game::step_towards({0, 0, 0}, {10, 0, 0}, 0.5f);
    CHECK(moved.x == 5.0f);

    vnc::game::TriggerState trigger;
    vnc::game::TriggerOptions trigger_options;
    trigger_options.require_visible = false;
    CHECK(*vnc::game::pick_trigger_target(candidates, center, trigger_options) == 1);
    CHECK(vnc::game::trigger_ready(trigger, trigger_options, 1.0));
    vnc::game::trigger_mark(trigger, 1.0);
    CHECK(!vnc::game::trigger_ready(trigger, trigger_options, 1.0));
    CHECK(vnc::game::trigger_ready(trigger, trigger_options, 1.1));

    const vnc::game::Point2 elsewhere{400.0f, 400.0f};
    CHECK(!vnc::game::pick_trigger_target(candidates, elsewhere, trigger_options).has_value());

    vnc::game::ResolverLimits limited;
    limited.max_children = 1;
    const vnc::game::DataModelResolver capped(table, world.reader(), kModule, limited);
    const auto capped_children = capped.children(*character);
    CHECK(capped_children.values.size() == 1);
    CHECK(capped_children.truncated);

    limited.max_children = 0;
    CHECK(!vnc::game::DataModelResolver(table, world.reader(), kModule, limited).usable());

    const auto missing = resolver.child_by_class(*character, "Player");
    CHECK(!missing.has_value());

    return 0;
}
