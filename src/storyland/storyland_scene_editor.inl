#include "src/storyland/storyland_scene_model_edit.h"
#include <set>
#include <tuple>

static bool storylandSceneSelectionInputActive() {
    if(gMode==StorylandMode::DtzArchive&&gDtzEmbeddedPreviewKind!=DtzEmbeddedPreviewKind::None)return false;
    return !gPlayTestGameMode &&
        (gMode == StorylandMode::ArchiveFile || gMode == StorylandMode::DtzArchive) &&
        (!gPlayTestActive || !gPlayTestPanelsHidden || gPlayTestDebugMenuOpen);
}

static bool sameStorylandSceneObject(const StorylandTestSceneItem& left, const StorylandTestSceneItem& right) {
    return left.kind == right.kind && left.area == right.area && left.index == right.index &&
        left.model == right.model && left.identity == right.identity;
}

static bool sameStorylandSceneItem(const StorylandTestSceneItem& left, const StorylandTestSceneItem& right) {
    return sameStorylandSceneObject(left,right) && left.compiledObject==right.compiledObject &&
        (!left.compiledObject || left.resource==right.resource);
}

using StorylandSceneItemKey = std::tuple<int, int, int, int, uint64_t, bool, int>;
static std::set<StorylandSceneItemKey> gTestSceneItemKeys;

static StorylandSceneItemKey storylandSceneItemKey(const StorylandTestSceneItem& item) {
    return {int(item.kind), item.area, item.index, item.model, item.identity,
        item.compiledObject, item.compiledObject ? item.resource : 0};
}

static StorylandArchiveBrowser* storylandSceneBrowser(int area) {
    if (area == -1) return gMode == StorylandMode::ArchiveFile ? &gArchiveBrowser : nullptr;
    if (area < 0 || size_t(area) >= gAreaArchives.size()) return nullptr;
    return area == gActiveAreaArchive ? &gArchiveBrowser : gAreaArchives[size_t(area)].browser.get();
}

static const StorylandTestSceneItem* selectedStorylandTestSceneItem() {
    if (gTestSceneSelection.kind == StorylandTestSceneKind::None) return nullptr;
    for (const auto& item : gTestSceneItems) {
        if (sameStorylandSceneItem(item, gTestSceneSelection)) {
            gTestSceneSelection = item;
            return &gTestSceneSelection;
        }
    }
    const auto& selected = gTestSceneSelection;
    bool exists = false;
    if (selected.kind == StorylandTestSceneKind::Building) {
        const auto* browser = storylandSceneBrowser(selected.area);
        exists = browser && selected.index >= 0 && size_t(selected.index) < browser->placements().size() &&
            browser->placements()[size_t(selected.index)].resourceIndex == uint32_t(selected.model);
        if(exists&&selected.identity) {
            const auto& placement=browser->placements()[size_t(selected.index)];
            exists=((uint64_t(placement.nativePoolHeader)<<32)|placement.nativePoolIndex)==selected.identity;
        }
    } else if (selected.kind == StorylandTestSceneKind::Vehicle) {
        exists = selected.index >= 0 && size_t(selected.index) < gPlayTestRuntime.vehicles.size() &&
            int(gPlayTestRuntime.vehicles[size_t(selected.index)].model) == selected.model &&
            gPlayTestRuntime.vehicles[size_t(selected.index)].psychicIdentity == selected.identity;
    } else if (selected.kind == StorylandTestSceneKind::Pedestrian) {
        exists = selected.index >= 0 && size_t(selected.index) < gPlayTestRuntime.pedestrians.size() &&
            int(gPlayTestRuntime.pedestrians[size_t(selected.index)].model) == selected.model &&
            gPlayTestRuntime.pedestrians[size_t(selected.index)].speechIdentity == selected.identity;
    } else if (selected.kind == StorylandTestSceneKind::MissionPedestrian) {
        const auto found = gPlayTestMissionEnvironment.missionCharacters.find(selected.index);
        exists = found != gPlayTestMissionEnvironment.missionCharacters.end() && found->second.model == selected.model &&
            found->second.speechIdentity == selected.identity;
    } else if (selected.kind == StorylandTestSceneKind::Object) {
        exists = std::any_of(gPlayTestMissionEnvironment.objects.begin(), gPlayTestMissionEnvironment.objects.end(),
            [&](const auto& object) { return object.handle == selected.index && object.model == selected.model &&
                object.psychicIdentity == selected.identity; });
    }
    if (exists) return &gTestSceneSelection;
    gTestSceneSelection = {};
    return nullptr;
}

static void beginStorylandSceneSelection(const GLdouble view[16], const GLdouble projection[16],
    const GLint viewport[4], int height) {
    gTestSceneItems.clear();
    gTestSceneItemKeys.clear();
    gTestSceneGeometry.clear();
    std::copy_n(view, 16, gTestSceneView.begin());
    std::copy_n(projection, 16, gTestSceneProjection.begin());
    std::copy_n(viewport, 4, gTestSceneViewport.begin());
    gTestSceneClientHeight = height;
    gTestSceneFrameReady = storylandSceneSelectionInputActive();
}

static void addStorylandSceneGeometry(StorylandScenePickGeometry geometry) {
    if (!gTestSceneFrameReady || geometry.vertices.empty() || geometry.triangles.empty()) return;
    if (gTestSceneItemKeys.insert(storylandSceneItemKey(geometry.item)).second)
        gTestSceneItems.push_back(geometry.item);
    gTestSceneGeometry.push_back(std::move(geometry));
}

static void collectStorylandScenePlacement(const StorylandArchiveBrowser& browser, int area,
    size_t placementIndex, const StorylandWorldMesh& mesh, const float* matrix, const StorylandWorldDrawVertices& stream) {
    if (!gTestSceneFrameReady || !storylandEditorVisibility.worldGeometry ||
        placementIndex >= browser.placements().size()) return;
    const auto& placement = browser.placements()[placementIndex];
    StorylandScenePickGeometry geometry;
    auto& item = geometry.item;
    item.kind = StorylandTestSceneKind::Building;
    item.area = area;
    item.index = int(placementIndex);
    item.model = int(placement.resourceIndex);
    item.resource = int(placement.resourceIndex);
    item.nativeModel = mesh.nativeModelInfoId;
    item.identity = placement.nativePoolIndex == UINT32_MAX ? 0 :
        (uint64_t(placement.nativePoolHeader) << 32) | placement.nativePoolIndex;
    item.position = {matrix[12], matrix[13], matrix[14]};
    item.heading = float(std::atan2(matrix[1], matrix[0]) * 57.295779513);
    item.name = browser.resourceDisplayName(placement.resourceIndex);
    if (item.nativeModel < 0 && placement.nativeInstanceIndex < gDtzArchive.nativeWorld().instances.size())
        item.nativeModel = int(gDtzArchive.nativeWorld().instances[placement.nativeInstanceIndex].modelId);
    StorylandSceneSelection::Matrix view{},undoView{};
    glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
    if(!StorylandSceneSelection::inverse(gTestSceneView,undoView))return;
    geometry.matrix=StorylandSceneSelection::multiply(undoView,view);
    geometry.minimum = mesh.bounds.minimum;
    geometry.maximum = mesh.bounds.maximum;
    geometry.vertices = mesh.vertices;
    if(!stream.displaced.empty()) {
        geometry.vertices.assign(stream.displaced.begin(),stream.displaced.end());
        geometry.minimum={stream.displaced.front().x,stream.displaced.front().y,stream.displaced.front().z};
        geometry.maximum=geometry.minimum;
        for(const auto& vertex:stream.displaced) {
            const std::array<double,3> point{vertex.x,vertex.y,vertex.z};
            for(size_t axis=0;axis<3;++axis) {
                geometry.minimum[axis]=std::min(geometry.minimum[axis],point[axis]);
                geometry.maximum[axis]=std::max(geometry.maximum[axis],point[axis]);
            }
        }
    }
    geometry.triangles = mesh.triangles;
    item.radius = float(std::max({1.0, mesh.bounds.maximum[0] - mesh.bounds.minimum[0],
        mesh.bounds.maximum[1] - mesh.bounds.minimum[1], mesh.bounds.maximum[2] - mesh.bounds.minimum[2]}));
    addStorylandSceneGeometry(std::move(geometry));
}

#include "src/storyland/storyland_scene_actor_capture.h"

struct StorylandSceneActorCapture {
    bool active = false;
    StorylandTestSceneItem item;
    StorylandSceneSelection::EmittedActorTriangles<StorylandWorldMeshVertex, StorylandWorldMeshTriangle> emitted;
};

static StorylandSceneActorCapture beginStorylandSceneActor(const StorylandTestSceneItem& item) {
    StorylandSceneActorCapture capture;
    if (!gTestSceneFrameReady || item.kind == StorylandTestSceneKind::None) return capture;
    capture.active = true;
    capture.item = item;
    return capture;
}

static void appendStorylandSceneActor(StorylandSceneActorCapture& capture,
    const std::array<GLfloat,14>* vertices, size_t count) {
    if (capture.active) capture.emitted.append(vertices, count);
}

static void finishStorylandSceneActor(StorylandSceneActorCapture& capture) {
    if (!capture.active || !gTestSceneFrameReady || capture.emitted.triangles.empty()) return;
    StorylandSceneSelection::Matrix modelView{}, undoView{};
    glGetDoublev(GL_MODELVIEW_MATRIX, modelView.data());
    if (!StorylandSceneSelection::inverse(gTestSceneView, undoView)) return;
    StorylandScenePickGeometry geometry;
    geometry.item = std::move(capture.item);
    geometry.matrix = StorylandSceneSelection::multiply(undoView, modelView);
    geometry.minimum = capture.emitted.minimum;
    geometry.maximum = capture.emitted.maximum;
    geometry.vertices = std::move(capture.emitted.vertices);
    geometry.triangles = std::move(capture.emitted.triangles);
    capture.active = false;
    addStorylandSceneGeometry(std::move(geometry));
}

static StorylandTestSceneItem storylandSceneActorItem(StorylandTestSceneKind kind, int index, int model,
    int nativeModel, uint64_t identity, const StorylandNativePoint& position, float heading, const std::string& name) {
    if(!gTestSceneFrameReady)return {};
    const auto assignIdentity=[](uint64_t& value) {
        if(!value) {
            if(!gPlayTestRuntime.nextPsychicIdentity)++gPlayTestRuntime.nextPsychicIdentity;
            value=gPlayTestRuntime.nextPsychicIdentity++;
        }
        return value;
    };
    if(kind==StorylandTestSceneKind::Vehicle&&index>=0&&size_t(index)<gPlayTestRuntime.vehicles.size())
        identity=assignIdentity(gPlayTestRuntime.vehicles[size_t(index)].psychicIdentity);
    else if(kind==StorylandTestSceneKind::Pedestrian&&index>=0&&size_t(index)<gPlayTestRuntime.pedestrians.size()) {
        auto& stored=gPlayTestRuntime.pedestrians[size_t(index)].speechIdentity;
        if(!stored)stored=storylandNewCharacterSpeechIdentity();
        identity=stored;
    } else if(kind==StorylandTestSceneKind::MissionPedestrian) {
        const auto found=gPlayTestMissionEnvironment.missionCharacters.find(index);
        if(found!=gPlayTestMissionEnvironment.missionCharacters.end()) {
            auto& stored=found->second.speechIdentity;
            if(!stored)stored=storylandNewCharacterSpeechIdentity();
            identity=stored;
        }
    } else if(kind==StorylandTestSceneKind::Object) {
        for(auto& object:gPlayTestMissionEnvironment.objects)
            if(object.handle==index&&object.model==model) {identity=assignIdentity(object.psychicIdentity);break;}
    }
    StorylandTestSceneItem item;
    item.kind = kind; item.index = index; item.model = model; item.nativeModel = nativeModel;
    item.identity = identity; item.position = position; item.heading = heading; item.name = name;
    return item;
}

static void captureStorylandCompiledSceneObject(uint32_t nativeModel, const std::array<float,16>& objectMatrix,
    const std::array<float,16>& frame, const StorylandWorldMesh& mesh, int area) {
    if(!gTestSceneFrameReady)return;
    for(const auto& object:gPlayTestMissionEnvironment.objects) {
        int32_t resolvedModel=object.model;
        if(resolvedModel<0) {
            std::string name=storylandMissionModelName(resolvedModel);
            name=name.substr(0,name.find_last_of('.'));
            uint32_t resolved=0;
            if(!gDtzArchive.findModelIdByName(name,resolved)||resolved>uint32_t(INT32_MAX))continue;
            resolvedModel=int32_t(resolved);
        }
        if(uint32_t(resolvedModel)!=nativeModel)continue;
        const auto candidate=storylandScriptObjectMatrix(object.x,object.y,object.z,
            object.rotationX,object.rotationY,object.heading);
        if(!std::equal(candidate.begin(),candidate.end(),objectMatrix.begin(),
            [](float left,float right){return std::abs(left-right)<.0001f;}))continue;
        StorylandScenePickGeometry geometry;
        geometry.item=storylandSceneActorItem(StorylandTestSceneKind::Object,object.handle,object.model,
            int(nativeModel),object.psychicIdentity,{object.x,object.y,object.z},object.heading,
            "Object "+std::to_string(object.handle)+" / model "+std::to_string(nativeModel)+
                " / resource "+std::to_string(mesh.resourceIndex));
        geometry.item.area=area;geometry.item.resource=int(mesh.resourceIndex);geometry.item.compiledObject=true;
        StorylandSceneSelection::Matrix view{},undoView{};
        glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
        if(!StorylandSceneSelection::inverse(gTestSceneView,undoView))return;
        geometry.matrix=StorylandSceneSelection::multiply(undoView,view);
        geometry.minimum=mesh.bounds.minimum;geometry.maximum=mesh.bounds.maximum;
        geometry.vertices=mesh.vertices;geometry.triangles=mesh.triangles;
        addStorylandSceneGeometry(std::move(geometry));
        break;
    }
}

static bool selectStorylandTestScenePoint(int x, int y) {
    if (!storylandSceneSelectionInputActive() || !gTestSceneFrameReady) return false;
    StorylandSceneSelection::Ray ray;
    if (!StorylandSceneSelection::screenRay(x, y, gTestSceneClientHeight, gTestSceneViewport,
        gTestSceneView, gTestSceneProjection, ray)) return false;
    const StorylandScenePickGeometry* best = nullptr;
    double nearest = ray.length;
    for (const auto& geometry : gTestSceneGeometry) {
        if (StorylandSceneSelection::meshHit(ray, geometry.matrix, geometry.minimum, geometry.maximum,
            geometry.vertices, geometry.triangles, nearest)) best = &geometry;
    }
    gTestSceneSelection = best ? best->item : StorylandTestSceneItem{};
    if (best) {
        gDearImGuiResourcesOpen = true;
        gTestSceneStatus = "Selected " + best->item.name + ". Right-click to replace its model or rebuild.";
    }
    if (gPreview) InvalidateRect(gPreview, nullptr, FALSE);
    return true;
}

static void drawStorylandSceneSelectionOverlay() {
    if (!gTestSceneFrameReady || !selectedStorylandTestSceneItem()) return;
    stopStoriesShaderProgram();
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
        GL_POLYGON_BIT | GL_LINE_BIT | GL_TEXTURE_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -1.0f);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glColor4f(1.0f, 0.0f, 0.0f, 0.58f);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix(); glLoadMatrixd(gTestSceneView.data());
    for (const auto& geometry : gTestSceneGeometry) {
        if (!sameStorylandSceneObject(geometry.item, gTestSceneSelection)) continue;
        glPushMatrix(); glMultMatrixd(geometry.matrix.data());
        glBegin(GL_TRIANGLES);
        for (const auto& triangle : geometry.triangles) {
            if (triangle.a >= geometry.vertices.size() || triangle.b >= geometry.vertices.size() ||
                triangle.c >= geometry.vertices.size()) continue;
            for (const auto index : {triangle.a, triangle.b, triangle.c}) {
                const auto& vertex = geometry.vertices[index];
                glVertex3f(vertex.x, vertex.y, vertex.z);
            }
        }
        glEnd(); glPopMatrix();
    }
    glPopMatrix(); glPopAttrib();
}

static void restoreStorylandSceneCamera() {
    if(!gTestSceneViewing)return;
    gPlayTestMissionEnvironment.camera=gTestSceneSavedCamera;
    gPlayTestMissionEnvironment.camera.restoreRequested=!gTestSceneSavedCamera.active;
    gTestSceneViewing=false;
}

static void focusStorylandScenePosition(const std::array<float, 4>& position) {
    if (gPlayTestActive) {
        auto& camera = gPlayTestMissionEnvironment.camera;
        if (!gTestSceneViewing) gTestSceneSavedCamera = camera;
        gTestSceneViewing = true;
        camera = {}; camera.active = true; camera.positionSet = true; camera.targetSet = true;
        camera.x = position[0] + 8; camera.y = position[1] - 8; camera.z = position[2] + 6;
        camera.targetX = position[0]; camera.targetY = position[1]; camera.targetZ = position[2]; camera.upZ = 1;
    } else {
        gPlayerCameraEnabled=false;
        gArchiveViewFocusActive = true; gArchiveSoloResourceId = -1;
        gArchiveViewFocusX = position[0]; gArchiveViewFocusY = position[1]; gArchiveViewFocusZ = position[2];
        gArchiveViewFocusSpan = std::max(8.0f, gTestSceneSelection.radius * 2);
        gModelDistance = 2.6f; gModelPanX = gModelPanY = 0;
    }
    if (gPreview) InvalidateRect(gPreview, nullptr, FALSE);
}

static void focusStorylandSceneSelection() {
    if (const auto* item = selectedStorylandTestSceneItem())
        focusStorylandScenePosition({item->position.x, item->position.y, item->position.z, item->heading});
}

static StorylandPlayTestAsset* storylandSceneAsset(const StorylandTestSceneItem& selected) {
    if (selected.kind == StorylandTestSceneKind::Vehicle && selected.model >= 0 &&
        size_t(selected.model) < gPlayTestVehicleAssets.size()) return &gPlayTestVehicleAssets[size_t(selected.model)];
    if (selected.kind == StorylandTestSceneKind::Pedestrian && selected.model >= 0 &&
        size_t(selected.model) < gPlayTestPedestrianAssets.size()) return &gPlayTestPedestrianAssets[size_t(selected.model)];
    const auto found = gPlayTestMissionCharacterAssets.find(selected.nativeModel);
    return found == gPlayTestMissionCharacterAssets.end() ? nullptr : &found->second;
}

static void replaceStorylandTestSceneModel(const StorylandTestSceneItem& selected) {
    if(selected.kind==StorylandTestSceneKind::Building||selected.compiledObject) {
        auto* source=storylandSceneBrowser(selected.area);
        std::string unavailable;
        if(!source) {gTestSceneStatus="The selected source archive is no longer loaded.";return;}
        if(!source->hasNativeScenery()&&!source->canReplaceWorldMeshResource(unavailable)) {
            gTestSceneStatus=unavailable;return;
        }
    }
    const std::wstring path = openFileDialog(L"Model files\0*.mdl;*.dff\0Leeds model\0*.mdl\0RenderWare model\0*.dff\0World mesh\0*.bin\0All files\0*.*\0");
    if (path.empty()) return;
    std::vector<uint8_t> bytes;
    std::string error, report;
    if (!readBinaryFileForUi(path, bytes, error)) { gTestSceneStatus = error; return; }
    auto* browser = (selected.kind == StorylandTestSceneKind::Building || selected.compiledObject) ? storylandSceneBrowser(selected.area) : nullptr;
    if (browser && !browser->hasNativeScenery()) {
        const uint32_t resource = uint32_t(selected.resource>=0?selected.resource:selected.model);
        if (browser->isPspCompiledWorldArchive()) {
            StorylandModelFile preview;
            if (!preview.loadFromMemory(bytes, path, error) ||
                !browser->previewPspWorldMeshResource(resource, preview, error)) {
                gTestSceneStatus = error; return;
            }
            gTestSceneStatus = "Live preview only: source coordinates are retained and existing texture slots are reused. "
                "PSP world mesh rebuilding is not available, so this preview cannot be saved.";
        } else {
            if (!browser->replaceWorldMeshResourceBytes(resource, bytes, report, error)) {
                gTestSceneStatus = error; return;
            }
            gTestSceneDirtyAreas.insert(selected.area);
            gTestSceneStatus = "Replaced the shared world model live. Rebuild the selected area's LVZ + IMG to keep it.";
        }
    } else {
        if (!gTestSceneEditedDtz.empty()) {
            gTestSceneStatus = "Rebuild the pending placement edits before replacing a GAME.DTZ model."; return;
        }
        StorylandModelFile replacement;
        auto* asset=storylandSceneAsset(selected);
        bool converted = false;
        if(selected.nativeModel<0 || !storylandReplaceNativeSceneModel(gDtzArchive,
            uint32_t(selected.nativeModel),bytes,path,asset?&asset->model:nullptr,replacement,report,error,&converted)) {
            gTestSceneStatus=error.empty()?"This selection has no verified native model entry.":error;
            return;
        }
        std::set<StorylandPlayTestAsset*> updated;
        const auto updateAsset=[&](StorylandPlayTestAsset& target) {
            if(!updated.insert(&target).second)return;
            target.model=replacement;
            target.materialColors=target.model.previewMaterialColors();
            ++target.geometryIdentity;
        };
        if(asset)updateAsset(*asset);
        for(auto& loaded:gPlayTestPedestrianAssets)
            if(int32_t(loaded.pedStats.modelId)==selected.nativeModel&&
                loaded.model.modelKind()==replacement.modelKind())updateAsset(loaded);
        for(auto& loaded:gPlayTestVehicleAssets)
            if(int32_t(loaded.vehicleDefinition.modelId)==selected.nativeModel&&
                loaded.model.modelKind()==replacement.modelKind())updateAsset(loaded);
        for(auto& loaded:gPlayTestAmbientPlaneAssets)
            if(int32_t(loaded.vehicleDefinition.modelId)==selected.nativeModel&&
                loaded.model.modelKind()==replacement.modelKind())updateAsset(loaded);
        const auto matchesName=[&](const std::string& loadedName) {
            if(loadedName.empty())return false;
            const auto stem=std::filesystem::u8path(loadedName).stem().u8string();
            uint32_t model=0;
            return gDtzArchive.findModelIdByName(stem,model)&&model==uint32_t(selected.nativeModel);
        };
        for(const auto& weapon:gPlayTestRuntime.weapons)
            if(weapon.modelId==selected.nativeModel&&weapon.visual<gPlayTestWeaponAssets.size())
                updateAsset(gPlayTestWeaponAssets[weapon.visual]);
        for(auto& loaded:gPlayTestWeaponAssets)
            if(matchesName(loaded.name))updateAsset(loaded);
        if(gPlayTestPlayerLoaded&&matchesName(gPlayTestPlayerName)) {
            gPlayTestPlayerModel=replacement;
            gPlayTestPlayerBlend={};
            if(!gCoopLocalCharacterName.empty())gCoopLocalMaterialColors=replacement.previewMaterialColors();
        }
        if(gCoopOriginalPlayer&&matchesName(gCoopOriginalPlayer->name))updateAsset(*gCoopOriginalPlayer);
        if(gCoopRemoteCharacter&&matchesName(gCoopRemoteCharacter->name)) {
            updateAsset(*gCoopRemoteCharacter);
            gPlayTestRemoteBlend={};
        }
        const auto missionAsset=gPlayTestMissionCharacterAssets.find(selected.nativeModel);
        if(missionAsset!=gPlayTestMissionCharacterAssets.end())updateAsset(missionAsset->second);
        gPlayTestObjectAtomicAssets.clear();
        gPlayTestMissionCharacterBlends.clear();
        gTestSceneDirtyNativeModels.insert(selected.nativeModel);
        const bool sceneryLoaded=gArchiveBrowser.hasNativeScenery()||
            std::any_of(gAreaArchives.begin(),gAreaArchives.end(),[](const auto& area) {
                return area.browser&&area.browser->hasNativeScenery();
            });
        const auto& instances=gDtzArchive.nativeWorld().instances;
        const bool sceneryUsesModel=std::any_of(instances.begin(),instances.end(),[&](const auto& instance) {
            return instance.modelId==uint32_t(selected.nativeModel);
        });
        if (sceneryLoaded&&sceneryUsesModel&&!refreshStorylandNativeScenery(error))
            gTestSceneStatus = "Archive model replaced; scenery refresh failed: " + error;
        else if (converted) gTestSceneStatus = "Converted and replaced the model live. Rebuild GAME.DTZ and IMG to save it. "
            "The source texture dictionary and collision were not imported.";
        else gTestSceneStatus = "Replaced the model live and updated its GAME.DTZ / IMG allocation. Rebuild to save both files.";
    }
    ++gDtzWorldTextureGeneration; ++gPlayTestGraphicsRevision;
    gTestSceneGeometry.clear(); gTestSceneItems.clear(); gTestSceneFrameReady = false;
    if (gPreview) InvalidateRect(gPreview, nullptr, FALSE);
}

static void rebuildStorylandSceneSelection() {
    const auto* item = selectedStorylandTestSceneItem();
    if (!item) { gTestSceneStatus = "Select a model on the map first."; return; }
    auto* browser = (item->kind == StorylandTestSceneKind::Building || item->compiledObject) ? storylandSceneBrowser(item->area) : nullptr;
    if (!browser || browser->hasNativeScenery()) {
        if (rebuildStorylandArchive(true, false, true)) {
            gTestSceneDirtyNativeModels.clear();
            gTestSceneStatus = "Rebuilt GAME.DTZ and its matching IMG with the live model replacements.";
        }
        return;
    }
    if (browser->hasPspWorldMeshPreview()) {
        gTestSceneStatus = "This PSP world replacement is a live preview only. PSP world mesh rebuilding is not available.";
        return;
    }
    if (!gTestSceneEditedDtz.empty()) {
        gTestSceneStatus = "Use Edit placement and rebuild in Scene tools to save the pending placement and model changes together.";
        gPlayTestDebugMenuOpen = true;
        return;
    }
    const auto lvz = saveFileDialogWithInitial(L"LVZ file\0*.lvz\0All files\0*.*\0", L"lvz", browser->lvzPath());
    if (lvz.empty()) return;
    const auto img = saveFileDialogWithInitial(L"IMG file\0*.img\0All files\0*.*\0", L"img",
        sameFolderSameStemWithExtension(lvz, L".img"));
    if (img.empty()) return;
    std::string error;
    if (!browser->saveLvzImgPair(lvz, img, browser->wasCompressedLvzInput(), error)) {
        gTestSceneStatus = error; return;
    }
    gTestSceneDirtyAreas.erase(item->area);
    gTestSceneStatus = "Rebuilt and verified the selected area's LVZ + IMG with the live replacement.";
}

static void drawStorylandSceneResourcePanel() {
    if (gPlayTestGameMode || (gMode != StorylandMode::ArchiveFile && gMode != StorylandMode::DtzArchive) ||
        (gMode==StorylandMode::DtzArchive&&gDtzEmbeddedPreviewKind!=DtzEmbeddedPreviewKind::None)) return;
    ImGui::TextWrapped("%s",storylandUiTextUtf8(gPlayTestActive ?
        L"Click a model to select it. Home hides the editor and restores game controls." :
        L"Click visible geometry to select it. Drag to orbit; right-click a model to replace or rebuild.").c_str());
    const auto* selected = selectedStorylandTestSceneItem();
    if (selected) {
        const auto item = *selected;
        ImGui::PushID("SceneResourceSelection");
        ImGui::SeparatorText(storylandUiTextUtf8(L"Selected on map").c_str());
        ImGui::Selectable(item.name.c_str(), true, ImGuiSelectableFlags_AllowDoubleClick);
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) focusStorylandSceneSelection();
        if (ImGui::BeginPopupContextItem("SelectedModelActions")) {
            if (ImGui::MenuItem(storylandUiTextUtf8(L"Frame selected").c_str())) focusStorylandSceneSelection();
            if (ImGui::MenuItem(storylandUiTextUtf8(L"Replace model live...").c_str())) replaceStorylandTestSceneModel(item);
            if (ImGui::MenuItem(storylandUiTextUtf8(L"Rebuild with replacements...").c_str())) rebuildStorylandSceneSelection();
            if (ImGui::MenuItem(storylandUiTextUtf8(L"Clear selection").c_str())) gTestSceneSelection = {};
            ImGui::EndPopup();
        }
        if (item.nativeModel >= 0) {
            ImGui::Text("Model ID: %d", item.nativeModel);
            size_t entry=0;std::string entryName;
            if(gDtzArchive.findModelDirEntryByModelId(uint32_t(item.nativeModel),entry,entryName)&&
                entry<gDtzArchive.dirEntries().size()) {
                const auto& resource=gDtzArchive.dirEntries()[entry];
                ImGui::TextWrapped("Resource: %s",entryName.c_str());
                ImGui::Text("IMG sector: %u  Allocation: %llu bytes",resource.startSector,
                    static_cast<unsigned long long>(resource.sectorCount)*2048ull);
            }
        }
        ImGui::Text("Position: %.3f, %.3f, %.3f", item.position.x, item.position.y, item.position.z);
        ImGui::Text("Heading: %.2f", item.heading);
        if (const auto* browser = (item.kind == StorylandTestSceneKind::Building || item.compiledObject) ? storylandSceneBrowser(item.area) : nullptr) {
            ImGui::Text("%s: %d   Resource: %d",item.compiledObject?"Object handle":"Placement",item.index,item.resource);
            ImGui::TextWrapped("Source: %s", narrow(browser->hasNativeScenery() ?
                gDtzArchive.sourcePath() : browser->lvzPath()).c_str());
            if (!item.compiledObject && item.index >= 0 && size_t(item.index) < browser->placements().size()) {
                const auto& placement = browser->placements()[size_t(item.index)];
                ImGui::Text("Sector: %u   Pass: %s", placement.sectorIndex, placement.passName.c_str());
            }
        } else ImGui::TextWrapped("Source: %s", narrow(gDtzArchive.sourcePath()).c_str());
        if (gTestSceneDirtyNativeModels.count(item.nativeModel) ||
            ((item.kind==StorylandTestSceneKind::Building||item.compiledObject)&&gTestSceneDirtyAreas.count(item.area)))
            ImGui::TextColored(ImVec4(1, .7f, .2f, 1), "Modified - rebuild to save");
        if(const auto* asset=storylandSceneAsset(item)) {
            ImGui::Text("Vertices: %zu  Triangles: %zu",asset->model.previewPoints().size(),asset->model.previewTriangles().size());
            if(ImGui::TreeNode(storylandUiTextUtf8(L"Textures used by this model").c_str())) {
                for(const auto& name:asset->textureNames)ImGui::BulletText("%s",name.c_str());
                ImGui::TreePop();
            }
        }
        if (ImGui::Button(storylandUiTextUtf8(L"Replace model live...").c_str())) replaceStorylandTestSceneModel(item);
        if (ImGui::Button(storylandUiTextUtf8(L"Rebuild with replacements...").c_str())) rebuildStorylandSceneSelection();
        ImGui::SameLine();
        if (ImGui::Button(storylandUiTextUtf8(L"Frame").c_str())) focusStorylandSceneSelection();
        ImGui::TextWrapped("%s",storylandUiTextUtf8(L"A model replacement affects every instance using that resource. Placement, collision and textures are retained.").c_str());
        ImGui::PopID();
    }
    if(gTestSceneViewing&&ImGui::Button(storylandUiTextUtf8(L"Return to player camera").c_str()))restoreStorylandSceneCamera();
    if (!gTestSceneStatus.empty()) ImGui::TextWrapped("%s", gTestSceneStatus.c_str());
    ImGui::Separator();
}
