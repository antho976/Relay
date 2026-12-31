# Cloth that swings: relay-art's hung(loose=) writes beside SK_X.glb a coarse mesh of what is loose (SK_X_Swing.glb, by point in its
# colour how far it may get and how stiff it is) and a list of what it hits (SK_X_Swing.json). What comes of them, beside SK_X:
#   PHYS_X_Swing   what the cloth hits: capsules and hulls on the body's bones, and its plates
#   CA_X           the cloth itself, an engine's Cloth Asset, made by its graph: open it, and each number is in a node
#   SK_X_Swing     the coarse mesh the graph reads. It is in no level
# and SK_X has it as its clothing data "Swing" on each section that swings, at its nearest version alone: farther off all goes with the
# skin again, and costs nothing. No component and no Blueprint has to know of it, and it swings under a leader pose too.
# Runs before import_art.py, which calls it.

SWING_PLUGINS = 'What is loose of %s swings with the engine\'s plugins "Chaos Cloth Asset" and "Chaos Cloth Asset Editor" of 5.9 (Edit, Plugins; in the .uproject ChaosClothAsset and ChaosClothAssetEditor; restart), which MetaHuman switches on by itself. They are off here, so all of it goes with the skin. Switch them on and bring it again'

# Centimetres, kilograms a square metre, and shares of 1; two numbers: by the stuff, the softest and the stiffest. Softer than this, by triangles of 4.5 cm,
# a cloak knots itself round the tails of a coat in the first quick turn and never comes free: silk differs from wool by its weight more than by its bend.
SWINGS = {"weight": (0.15, 0.6), "stretch": 1.0, "bend": (0.85, 1.0), "buckle": (0.65, 0.9), "drag": 0.01, "still": 0.1, "off": 1.2, "rubs": 0.4, "apart": 1.0, "rounds": 2, "most_rounds": 8, "steps": 2, "goes_along": 0.75}


def swing_ready():
    if hasattr(unreal, "ChaosClothAsset"):
        unreal.load_module("PhysicsAssetEditor")  # not there until somebody opens one
    return all(hasattr(unreal, name) for name in ("ChaosClothAsset", "DataflowScriptingSubsystem", "ChaosClothAssetToolsBlueprintLibrary", "PhysicsAssetEditorSubsystem", "DataflowBlueprintLibrary"))


def swing_file(said, folder, mesh):
    """The coarse mesh, on the skeleton of SK_X."""
    file, skeleton = said["file"], mesh.get_editor_property("skeleton")
    name = os.path.splitext(os.path.basename(file))[0]
    path = "%s/%s" % (folder, name)
    if asset_exists(path):
        why = renew(path, name, file)
        if why:
            raise RuntimeError("%s: %s" % (name, why))
    else:
        plain = plain_pipeline(skeleton, False)
        plain.get_editor_property("mesh_pipeline").set_editor_property("create_physics_asset", False)
        bring_new(file, folder, plain, {}, {short(package(skeleton)): package(skeleton)})
    return load(path)


def swing_shapes(path, said, mesh):
    """What it hits. The asset stays when it is there, as a mesh or a cloth that loses what it refers to is one the import does not save; its bodies are new."""
    by = unreal.get_editor_subsystem(unreal.PhysicsAssetEditorSubsystem)
    asset = load(path) if asset_exists(path) else by.create_physics_asset(path, mesh)
    for i in reversed(range(by.get_body_count(asset))):
        by.delete_body(asset, i)
    bones = unreal.SkeletonModifier()
    bones.set_skeletal_mesh(mesh)
    lost = []
    for shape in said["shapes"]:
        body = by.find_body_index(asset, shape["bone"])
        if body < 0:
            body = by.create_empty_body(asset, shape["bone"])
        back = bones.get_bone_transform(shape["bone"], True).inverse()
        at = lambda p: back.transform_location(unreal.Vector(*p))
        if "p" in shape:
            done = by.add_convex_to_body(asset, body, [at(p) for p in shape["p"]], unreal.Transform())
        else:
            a, b = at(shape["a"]), at(shape["b"])
            done = by.add_tapered_capsule_to_body(asset, body, (a + b) * 0.5, unreal.MathLibrary.make_rot_from_z(a - b), shape["r"][0], shape["r"][1], (a - b).length())
        if done is not None and done is not True and int(done) < 0:
            lost.append(shape["bone"])
    lib.save_asset(path)
    # A hull is only worked out when its asset is loaded; one that is not brings the engine down with the first cloth that asks for it.
    unreal.EditorLoadingAndSavingUtils.reload_packages([asset.get_outermost()], unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE)
    asset = load(path)
    if lost:
        wrong(asset, "the engine took no shape for %s, and cloth goes through there" % ", ".join(lost))
    return asset


def swing_sections(mesh):
    by = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    names = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("materials")]
    return dict((names[by.get_lod_material_slot(mesh, 0, i)], i) for i in range(by.get_num_sections(mesh, 0)))


class SwingGraph(object):
    """The graph of a Cloth Asset, a node after the other."""

    def __init__(self, path):
        self.by = unreal.get_editor_subsystem(unreal.DataflowScriptingSubsystem)
        if asset_exists(path):
            self.asset = load(path)
            self.graph = self.by.get_dataflow_from_asset(self.asset)
            nodes = self.by.get_graph_info(self.graph, "").get_editor_property("nodes")
            self.by.remove_nodes(self.graph, [str(n.get_editor_property("path")) for n in nodes])
        else:
            self.asset = self.by.create_asset_with_dataflow(unreal.ChaosClothAsset, path, "")
            self.graph = self.by.get_dataflow_from_asset(self.asset)
        self.x, self.y, self.last = 0, 0, None

    def node(self, sort, **said):
        self.x += 320
        name = str(self.by.add_node(self.graph, "", sort, "", unreal.Vector2D(self.x, self.y)).get_editor_property("path"))
        if said:
            self.by.set_node_properties(self.graph, name, said)
        return name

    def link(self, a, b):
        self.by.add_link(self.graph, a, b)

    def then(self, sort, **said):
        name = self.node("FChaosClothAsset" + sort if not sort.startswith("FDataflow") else sort, **said)
        self.link(self.last, name + ".Collection")
        self.last = name + ".Collection"
        return name

    def mesh(self, mesh, section, coarse):
        self.last = self.node("FChaosClothAssetSkeletalMeshImportNode_v2", SkeletalMesh=mesh.get_path_name(), bImportSimMesh=str(coarse), bImportRenderMesh=str(not coarse), UVChannel="-1" if coarse else "0", bImportSingleSection="True", SectionIndex=str(section)) + ".Collection"
        return self.last

    def pins(self, name):
        return [str(p.get_editor_property("path")) for p in self.by.get_node_info(self.graph, name).get_editor_property("pins")]

    def merge(self, many):
        if len(many) > 1:
            name = self.node("FChaosClothAssetMergeClothCollectionsNode_v2")
            if len(many) > 2:
                self.by.add_node_pins(self.graph, name, len(many) - 2)
            for i, one in enumerate(many):
                self.link(one, "%s.Collections[%d]" % (name, i))
            many = [name + ".Collection"]
        self.last = many[0]


def swing_cloth(path, said, mesh, coarse, hits):
    weighted = lambda low, high=None, by="": '(bIsAnimatable=True,Low=%g,High=%g,WeightMap="%s")' % (low, low if high is None else high, by)
    named = lambda name: '(StringValue="%s")' % name
    g, fine, sims, s = SwingGraph(path), swing_sections(mesh), swing_sections(coarse), SWINGS
    ends, maps = [], []
    for row, piece in enumerate(said["pieces"]):
        g.x, g.y = 0, row * 700
        g.mesh(coarse, sims[piece["sim"]], False)
        for channel, name in (("Red", "Loose"), ("Green", "Stuff")):
            g.then("FDataflowVertexColorToAttributeNode", ColorChannel=channel, AttributeName=name, VertexGroup='(Name="RenderVertices")')
        colours, g.x, g.y = g.last, 320, g.y + 300
        g.mesh(coarse, sims[piece["sim"]], True)
        for name in ("Loose", "Stuff"):
            maps.append(g.then("WeightMapNode", OutputName=named(name), InputName=named(name), TransferType="UseRenderMesh", MeshTarget="Simulation", MapOverrideType="ReplaceAll"))
            g.link(colours, maps[-1] + ".TransferCollection")
        # Which of two layers is the outer it knows by the number, and which side is out by the sheet's front: relay-art writes each with its front outward.
        g.then("ProceduralSelectionNode", OutputName="All", Group='(Name="SimFaces")')
        g.then("SelectionToIntMapNode", SelectionName=named("All"), IntMapName=named("SelfCollisionLayers"), SelectedValue=str(piece["layer"]))
        # Each piece leads its own sections alone: of two that touch, a point would go with whichever is nearer.
        sheet = g.last
        g.merge([sheet] + [g.mesh(mesh, fine[slot], False) for slot in piece["slots"]])
        g.then("ProxyDeformerNode_v2", bUseMultipleInfluences="False")
        ends.append(g.last)
    g.y = 0
    g.merge(ends)
    g.then("SetPhysicsAssetNode", PhysicsAsset=hits.get_path_name())
    g.then("SimulationSolverConfigNode", NumIterations=str(s["rounds"]), MaxNumIterations=str(s["most_rounds"]), NumSubstepsImported="(ImportedValue=%d)" % s["steps"])
    g.then("SimulationMassConfigNode", DensityWeighted='(Low=%g,High=%g,WeightMap="Stuff")' % s["weight"])
    g.then("SimulationStretchConfigNode", StretchStiffness=weighted(s["stretch"]), AreaStiffness=weighted(s["stretch"]))
    g.then("SimulationBendingConfigNode", BendingStiffness=weighted(s["bend"][0], s["bend"][1], "Stuff"), BucklingStiffness=weighted(s["buckle"][0], s["buckle"][1], "Stuff"))
    far = g.then("SimulationMaxDistanceConfigNode", MaxDistance=weighted(said["most_cm"], 0, "Loose"))
    g.then("SimulationLongRangeAttachmentConfigNode_v2", TetherScale=weighted(1.02))
    g.then("SimulationDampingConfigNode", DampingCoefficientWeighted=weighted(s["drag"]), LocalDampingLinearCoefficient=str(s["still"]))
    g.then("SimulationCollisionConfigNode", CollisionThicknessImported="(ImportedValue=%g)" % s["off"], FrictionCoefficientWeighted=weighted(s["rubs"]))
    g.then("SimulationVelocityScaleConfigNode", LinearVelocityScale="(X=%g,Y=%g,Z=%g)" % ((s["goes_along"],) * 3), AngularVelocityScale=str(s["goes_along"]))
    g.then("SimulationSelfCollisionConfigNode", SelfCollisionThicknessWeighted=weighted(s["apart"]), bSelfCollideAgainstAllKinematicVertices="True", SelfCollisionDisableNeighborDistance="2", SelfCollisionLayers=named("SelfCollisionLayers"))
    blend = g.then("SkinningBlendNode")
    g.link(far + ".KinematicVertices3D", next(p for p in g.pins(blend) if "KinematicVertices3D" in p))
    end = g.node("FChaosClothAssetTerminalNode_v2")
    g.link(g.last, g.pins(end)[0])
    g.by.set_dataflow_terminal(g.asset, end)
    for name in maps:
        g.by.execute_node_function(g.graph, name, "Transfer")
    unreal.DataflowBlueprintLibrary.regenerate_asset_from_dataflow(g.asset)
    touch(g.asset)
    return g.asset


def swinging(mesh, facts, folder, renewed):
    """What is loose of it swings. After its materials have their slots, before a body wears it."""
    said = facts.get("swing")
    if not said and not tag(mesh, "RelaySwing"):
        return
    by = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    had = [str(one.get_name()) for one in mesh.get_editor_property("mesh_clothing_assets") if one]
    if not said:
        if "Swing" in had:
            by.remove_clothing_data(mesh, "Swing")
        tag(mesh, "RelaySwing", "")
        touch(mesh)
        say("notes", "nothing of %s is loose any more: hung(loose=)" % mesh.get_name())
        return
    if not swing_ready():
        say("notes", SWING_PLUGINS % mesh.get_name())
        return
    plain = re.sub("^SKM?_", "", facts["name"])
    path, hits = "%s/CA_%s" % (folder, plain), "%s/PHYS_%s_Swing" % (folder, plain)
    word = "%s %s" % (said["md5"], DRAWN["Swing"])
    if asset_exists(path) and tag(load(path), "RelaySwing") == word and "Swing" in had and not renewed and not ARGS.get("all"):
        answer["unchanged"].append(short(path))
        return
    new = not asset_exists(path)
    if not new and not tag(load(path), "RelaySwing"):
        say("failed", "%s is there and is not from here: what is loose of %s does not swing" % (path, mesh.get_name()))
        return
    began = time.time()
    coarse = swing_file(said, folder, mesh)
    fine = swing_sections(mesh)
    lost = [slot for piece in said["pieces"] for slot in piece["slots"] if slot not in fine]
    if lost:
        wrong(mesh, "%s swings by its file and is no part of the mesh in the game: export it again, .glb and _Swing together" % ", ".join(lost))
        return
    if "Swing" in had:
        by.remove_clothing_data(mesh, "Swing")
    cloth = swing_cloth(path, said, mesh, coarse, swing_shapes(hits, said, mesh))
    made = unreal.ChaosClothAssetToolsBlueprintLibrary.create_chaos_clothing_data(mesh, cloth, "Swing")
    data, why = made if isinstance(made, tuple) else (made, "")
    if data is None:
        wrong(mesh, "the engine made no cloth of what is loose: %s. It goes with the skin" % why)
        return
    by.add_clothing_data(mesh, data, "Swing")
    for piece in said["pieces"]:
        for slot in piece["slots"]:
            if by.bind_clothing_data_to_section(mesh, "Swing", 0, fine[slot], 0) is None:
                wrong(mesh, "the engine could not lead %s by its coarse cloth: it goes with the skin" % slot)
    tag(cloth, "RelaySwing", word)
    tag(mesh, "RelaySwing", "yes")
    touch(mesh)
    answer["new" if new else "renewed"].append(short(path))
    checked.setdefault(mesh.get_name(), {})["swings"] = {"slots": [slot for piece in said["pieces"] for slot in piece["slots"]], "points": said["points"], "loose": said["free"], "seconds": round(time.time() - began, 1)}
    if new:
        say("notes", "%s swings by itself in play, in a film and in Simulate; an editor's still view shows it at rest. How it does: the nodes of %s. A figure that is set down elsewhere at once: Force Next Update Teleport And Reset on its component Outfit" % (mesh.get_name(), short(path)))
