// Opening a project from the Editor's --project option (DEC-80.1): the project's folders, its
// aegis.project file and the per-user area.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

#include <gtest/gtest.h>

#include "editor/project_paths.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/rendering/rendering_settings.hpp"
#include "engine/scene/editor_ids.hpp"

namespace {

using editor::ProjectPaths;

std::string readText(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

class ProjectPathsTest : public testing::Test {
protected:
    void SetUp() override {
        const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
        root_ = std::filesystem::temp_directory_path() / "aegis-project-paths-tests" /
                (std::string(info->test_suite_name()) + '-' + info->name());
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        ASSERT_FALSE(error);
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }

    std::filesystem::path root_;
};

TEST_F(ProjectPathsTest, Paths_OfRoot_AreInsideTheProject) {
    const ProjectPaths paths(root_ / "Game");
    EXPECT_EQ(paths.projectFile(), root_ / "Game" / "aegis.project");
    EXPECT_EQ(paths.assetsFolder(), root_ / "Game" / "Assets");
    EXPECT_EQ(paths.userLocalArea(), root_ / "Game" / ".aegis" / "user");
}

TEST_F(ProjectPathsTest, AssetName_FileInsideProject_IsRelativeWithForwardSlashes) {
    const ProjectPaths paths(root_ / "Game");
    const std::filesystem::path file = root_ / "Game" / "Assets" / "Level1.scene";
    EXPECT_EQ(paths.assetName(file), "Assets/Level1.scene");
    EXPECT_EQ(paths.fromAssetName("Assets/Level1.scene"), file.lexically_normal());
}

TEST_F(ProjectPathsTest, AssetName_FileOutsideProject_IsTheFullPath) {
    const ProjectPaths paths(root_ / "Game");
    const std::filesystem::path file = root_ / "Elsewhere" / "Level1.scene";
    EXPECT_EQ(paths.assetName(file), file.lexically_normal().generic_string());
    EXPECT_EQ(paths.fromAssetName(paths.assetName(file)), file.lexically_normal());
}

TEST_F(ProjectPathsTest, OpenProjectFolder_FolderWithoutProjectFile_CreatesProject) {
    const editor::OpenedProject opened =
        editor::openProjectFolder(root_ / "MyGame", [] { return std::string("abc123"); });

    ASSERT_TRUE(opened.paths.has_value()) << opened.error;
    EXPECT_TRUE(opened.created);
    EXPECT_EQ(opened.metadata.name, "MyGame");
    EXPECT_EQ(opened.metadata.id, "abc123");
    EXPECT_EQ(opened.metadata.editorIdWatermark, engine::noEntity);
    EXPECT_TRUE(std::filesystem::is_regular_file(opened.paths->projectFile()));
    EXPECT_TRUE(std::filesystem::is_directory(opened.paths->assetsFolder()));
    EXPECT_EQ(readText(opened.paths->userLocalArea() / ".gitignore"), "*\n");
}

TEST_F(ProjectPathsTest, OpenProjectFolder_TrailingSeparator_NamesProjectAfterFolder) {
    const editor::OpenedProject opened =
        editor::openProjectFolder((root_ / "MyGame").string() + "/");
    ASSERT_TRUE(opened.paths.has_value()) << opened.error;
    EXPECT_EQ(opened.metadata.name, "MyGame");
}

TEST_F(ProjectPathsTest, OpenProjectFolder_ExistingProject_KeepsItsIdNameAndWatermark) {
    const editor::OpenedProject first = editor::openProjectFolder(root_ / "MyGame");
    ASSERT_TRUE(first.paths.has_value()) << first.error;
    editor::ProjectMetadata changed = first.metadata;
    changed.name = "Renamed";
    changed.editorIdWatermark = engine::EntityId{42};
    ASSERT_EQ(editor::writeProjectMetadata(first.paths->projectFile(), changed), "");

    const editor::OpenedProject second = editor::openProjectFolder(root_ / "MyGame");
    ASSERT_TRUE(second.paths.has_value()) << second.error;
    EXPECT_FALSE(second.created);
    EXPECT_EQ(second.metadata.id, first.metadata.id);
    EXPECT_EQ(second.metadata.name, "Renamed");
    EXPECT_EQ(second.metadata.editorIdWatermark, engine::EntityId{42});
}

TEST_F(ProjectPathsTest, OpenProjectFolder_DamagedProjectFile_IsRefused) {
    std::filesystem::create_directories(root_ / "Broken");
    std::ofstream(root_ / "Broken" / "aegis.project") << "{ not json";

    const editor::OpenedProject opened = editor::openProjectFolder(root_ / "Broken");
    EXPECT_FALSE(opened.paths.has_value());
    EXPECT_NE(opened.error.find("not valid JSON"), std::string::npos);
}

// srs.fr.2.105: IDs from 2^32 up are the runtime's, so no project can have issued them.
TEST_F(ProjectPathsTest, OpenProjectFolder_WatermarkInTheRuntimeRange_IsRefused) {
    const editor::OpenedProject first = editor::openProjectFolder(root_ / "MyGame");
    ASSERT_TRUE(first.paths.has_value()) << first.error;
    editor::ProjectMetadata changed = first.metadata;
    changed.editorIdWatermark = engine::lastEditorEntityId;
    ASSERT_EQ(editor::writeProjectMetadata(first.paths->projectFile(), changed), "");
    EXPECT_TRUE(editor::openProjectFolder(root_ / "MyGame").paths.has_value());

    changed.editorIdWatermark = engine::firstRuntimeEntityId;
    ASSERT_EQ(editor::writeProjectMetadata(first.paths->projectFile(), changed), "");
    const editor::OpenedProject opened = editor::openProjectFolder(root_ / "MyGame");
    EXPECT_FALSE(opened.paths.has_value());
    EXPECT_NE(opened.error.find("runtime ID range"), std::string::npos) << opened.error;
}

// srs.fr.2.107: an ID issued for content that is discarded stays used, also after the project is
// opened again.
TEST_F(ProjectPathsTest, IdOfDiscardedContent_IsNotIssuedAfterReopening) {
    const auto issueOne = [this] {
        editor::OpenedProject opened = editor::openProjectFolder(root_ / "MyGame");
        EXPECT_TRUE(opened.paths.has_value()) << opened.error;
        engine::EditorIdAllocator ids(opened.metadata.editorIdWatermark, [&opened](auto watermark) {
            opened.metadata.editorIdWatermark = watermark;
            return editor::writeProjectMetadata(opened.paths->projectFile(), opened.metadata)
                .empty();
        });
        return ids.next().id; // nothing keeps the entity: no scene is saved
    };

    EXPECT_EQ(issueOne(), engine::EntityId{1});
    EXPECT_EQ(issueOne(), engine::EntityId{2});
}

TEST_F(ProjectPathsTest, WriteProjectMetadata_UnknownMembers_AreKept) {
    std::filesystem::create_directories(root_);
    const std::filesystem::path file = root_ / "aegis.project";
    std::ofstream(file) << R"({"format":"aegis-project","version":1,"id":"x","name":"n",)"
                        << R"("buildSettings":{"scenes":[]}})";

    editor::ProjectMetadata metadata;
    metadata.id = "x";
    metadata.name = "n";
    metadata.editorIdWatermark = engine::EntityId{7};
    ASSERT_EQ(editor::writeProjectMetadata(file, metadata), "");

    EXPECT_NE(readText(file).find("buildSettings"), std::string::npos);
    const editor::ProjectMetadataResult read = editor::readProjectMetadata(file);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.editorIdWatermark, engine::EntityId{7});
}

TEST_F(ProjectPathsTest, MakeProjectId_TwoCalls_GiveDifferentHexIds) {
    const std::string a = editor::makeProjectId();
    const std::string b = editor::makeProjectId();
    EXPECT_EQ(a.size(), 32U);
    EXPECT_EQ(a.find_first_not_of("0123456789abcdef"), std::string::npos);
    EXPECT_NE(a, b);
}

} // namespace

// US-4.2: a project without Rendering settings uses the factory defaults of srs.fr.27.43.
TEST_F(ProjectPathsTest, ReadProjectMetadata_NoRenderingMember_GivesFactoryDefaults) {
    std::filesystem::create_directories(root_);
    const std::filesystem::path file = root_ / "aegis.project";
    std::ofstream(file) << R"({"format":"aegis-project","version":1,"id":"x","name":"n"})";

    const editor::ProjectMetadataResult read = editor::readProjectMetadata(file);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.rendering, engine::rendering::RenderingSettings{});
    EXPECT_EQ(read.metadata.rendering.clearColor, 0x000000FFu);
    EXPECT_TRUE(read.metadata.rendering.vsync);
    EXPECT_EQ(read.metadata.rendering.targetFramesPerSecond, 60);
    EXPECT_EQ(read.metadata.rendering.textureFilter, engine::rendering::TextureFilter::Point);
}

// US-4.2: the Rendering settings are written and read back; an out-of-range Target FPS
// (srs.fr.27.40) or an unknown filter keeps its default instead of refusing the project.
TEST_F(ProjectPathsTest, RenderingSettings_WrittenAndRead_RoundTripAndBadValuesKeepDefaults) {
    std::filesystem::create_directories(root_);
    const std::filesystem::path file = root_ / "aegis.project";
    editor::ProjectMetadata metadata;
    metadata.id = "x";
    metadata.name = "n";
    metadata.rendering.clearColor = 0x336699FFu;
    metadata.rendering.vsync = false;
    metadata.rendering.targetFramesPerSecond = 0;
    metadata.rendering.textureFilter = engine::rendering::TextureFilter::Bilinear;
    ASSERT_EQ(editor::writeProjectMetadata(file, metadata), "");
    EXPECT_NE(readText(file).find("\"#336699\""), std::string::npos);

    editor::ProjectMetadataResult read = editor::readProjectMetadata(file);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.rendering, metadata.rendering);

    std::ofstream(file) << R"({"format":"aegis-project","version":1,"id":"x","name":"n",)"
                        << R"("rendering":{"clearColor":"red","targetFps":10,)"
                        << R"("textureFilter":"Trilinear","vsync":false}})";
    read = editor::readProjectMetadata(file);
    ASSERT_TRUE(read.succeeded()) << read.error;
    EXPECT_EQ(read.metadata.rendering.clearColor, 0x000000FFu);
    EXPECT_EQ(read.metadata.rendering.targetFramesPerSecond, 60);
    EXPECT_EQ(read.metadata.rendering.textureFilter, engine::rendering::TextureFilter::Point);
    EXPECT_FALSE(read.metadata.rendering.vsync);
}
