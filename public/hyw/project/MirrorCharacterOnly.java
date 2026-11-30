import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.util.HashSet;
import java.util.Set;
import org.umamo.format.moc3.moc.MocCodec;
import org.umamo.format.moc3.moc.Section;

/** Reflect the character rig while leaving root-level input indicators untouched. */
public final class MirrorCharacterOnly {
  private static final String ROOT_ID = "P2LDeformer_5a39a52aab881ce73972f334";
  private static final float CHARACTER_OFFSET_X = 0.04f;

  public static void main(String[] args) throws Exception {
    if (args.length != 3) throw new IllegalArgumentException("INPUT.moc3 OUTPUT.moc3 ROOT_MESH_IDS.txt");
    Set<String> expectedRootMeshes = new HashSet<>(Files.readAllLines(Path.of(args[2])));
    if (expectedRootMeshes.isEmpty()) throw new IllegalStateException("Expected root mesh list is empty");
    byte[] original = Files.readAllBytes(Path.of(args[0]));
    byte[] changed = original.clone();
    var model = MocCodec.INSTANCE.read(original);
    if (model.isBigEndian()) throw new IllegalStateException("Unsupported byte order");
    var s = model.getSections();
    var canvas = model.getCanvasInfo();
    if (canvas == null || canvas.getOriginX() * 2f != canvas.getWidth()) throw new IllegalStateException("Expected centered canvas");
    var deformerIds = s.idArray(Section.DEFORMER_ID);
    var meshIds = s.idArray(Section.ARTMESH_ID);
    int[] deformerTypes = s.intArray(Section.DEFORMER_TYPE);
    int[] deformerParents = s.intArray(Section.DEFORMER_PARENT);
    int[] local = s.intArray(Section.DEFORMER_LOCAL_INDEX);
    int root = deformerIds.indexOf(ROOT_ID);
    if (root < 0 || deformerTypes[root] != 0 || deformerParents[root] != -1) throw new IllegalStateException("Unexpected root warp");
    int targetWarp = local[root];
    int[] meshParents = s.intArray(Section.ARTMESH_PARENT_DEFORMER);
    Set<String> rootMeshNames = new HashSet<>();
    for (int mesh = 0; mesh < meshIds.size(); mesh++) {
      if (meshParents[mesh] == -1) {
        rootMeshNames.add(meshIds.get(mesh));
      } else if (!descendsFrom(meshParents[mesh], root, deformerParents)) {
        throw new IllegalStateException("Unexpected mesh ancestry: " + meshIds.get(mesh));
      }
    }
    if (!rootMeshNames.equals(expectedRootMeshes)) throw new IllegalStateException("Unexpected root meshes: " + rootMeshNames);
    for (byte flag : s.byteArray(Section.ARTMESH_CONSTANT_FLAGS))
      if ((flag & 4) == 0) throw new IllegalStateException("A mesh is not double-sided");

    int[] warpBases = s.intArray(Section.WARP_KEYFORM_BASE);
    int[] warpCounts = s.intArray(Section.WARP_KEYFORM_COUNT);
    int[] warpPoints = s.intArray(Section.WARP_CONTROL_POINT_COUNT);
    int[] warpOffsets = s.intArray(Section.WARP_KEYFORM_INDEX);
    int[] meshBases = s.intArray(Section.ARTMESH_KEYFORM_BASE);
    int[] meshCounts = s.intArray(Section.ARTMESH_KEYFORM_COUNT);
    int[] meshPoints = s.intArray(Section.ARTMESH_VERTEX_COUNT);
    int[] meshOffsets = s.intArray(Section.KEYFORM_POSITION_INDEX);
    int[] recordBinding = s.intArray(Section.BLENDSHAPE_RECORD_BINDING);
    int[] recordBase = s.intArray(Section.BLENDSHAPE_RECORD_BASE);
    int[] bindingCounts = s.intArray(Section.BLENDSHAPE_BINDING_KEY_COUNT);
    float[] positions = s.floatArray(Section.KEYFORM_POSITION_VALUES);
    Set<Integer> selected = new HashSet<>();
    for (int form = 0; form < warpCounts[targetWarp]; form++)
      addPositions(selected, warpOffsets[warpBases[targetWarp] + form], warpPoints[targetWarp], positions.length);
    int[] blendMeshObjects = s.intArray(Section.BLENDSHAPE_MESH_OBJECT);
    int[] blendMeshStarts = s.intArray(Section.BLENDSHAPE_MESH_RECORD_START);
    int[] blendMeshCounts = s.intArray(Section.BLENDSHAPE_MESH_RECORD_COUNT);
    for (int warp = 0; warp < warpBases.length; warp++) if (warp != targetWarp)
      for (int form = 0; form < warpCounts[warp]; form++)
        ensureDisjoint(selected, warpOffsets[warpBases[warp] + form], warpPoints[warp]);
    for (int mesh = 0; mesh < meshBases.length; mesh++)
      for (int form = 0; form < meshCounts[mesh]; form++)
        ensureDisjoint(selected, meshOffsets[meshBases[mesh] + form], meshPoints[mesh]);
    int[] blendWarpObjects = s.intArray(Section.BLENDSHAPE_WARP_OBJECT);
    int[] blendWarpStarts = s.intArray(Section.BLENDSHAPE_WARP_RECORD_START);
    int[] blendWarpCounts = s.intArray(Section.BLENDSHAPE_WARP_RECORD_COUNT);
    for (int group = 0; group < blendWarpObjects.length; group++) {
      int warp = blendWarpObjects[group];
      if (warp == targetWarp) throw new IllegalStateException("Root warp has blend shapes");
      for (int record = blendWarpStarts[group]; record < blendWarpStarts[group] + blendWarpCounts[group]; record++)
        for (int key = 0; key < bindingCounts[recordBinding[record]]; key++)
          ensureDisjoint(selected, warpOffsets[recordBase[record] + key], warpPoints[warp]);
    }
    for (int group = 0; group < blendMeshObjects.length; group++) {
      int mesh = blendMeshObjects[group];
      for (int record = blendMeshStarts[group]; record < blendMeshStarts[group] + blendMeshCounts[group]; record++)
        for (int key = 0; key < bindingCounts[recordBinding[record]]; key++)
          ensureDisjoint(selected, meshOffsets[recordBase[record] + key], meshPoints[mesh]);
    }
    if (s.intArray(Section.BLENDSHAPE_ROTATION_OBJECT).length != 0) throw new IllegalStateException("Unexpected rotation blend shape");

    var output = ByteBuffer.wrap(changed).order(ByteOrder.LITTLE_ENDIAN);
    int positionBase = model.getOffsets()[Section.KEYFORM_POSITION_VALUES.indexIn(model.getVersion())];
    Set<Integer> allowed = new HashSet<>();
    for (int index : selected) writeFloat(output, allowed, positionBase + index * Float.BYTES, -positions[index] + CHARACTER_OFFSET_X);
    int[] rotationBases = s.intArray(Section.ROTATION_KEYFORM_BASE);
    int[] rotationCounts = s.intArray(Section.ROTATION_KEYFORM_COUNT);
    if (rotationBases.length != 1) throw new IllegalStateException("Unexpected rotation count");
    int[] reflect = s.intArray(Section.ROTATION_REFLECT_X);
    float[] angles = s.floatArray(Section.ROTATION_ANGLE);
    float[] baseAngles = s.floatArray(Section.ROTATION_BASE_ANGLE);
    int reflectBase = model.getOffsets()[Section.ROTATION_REFLECT_X.indexIn(model.getVersion())];
    int angleBase = model.getOffsets()[Section.ROTATION_ANGLE.indexIn(model.getVersion())];
    int baseAngleBase = model.getOffsets()[Section.ROTATION_BASE_ANGLE.indexIn(model.getVersion())];
    for (int rotation = 0; rotation < rotationBases.length; rotation++) {
      writeFloat(output, allowed, baseAngleBase + rotation * Float.BYTES, -baseAngles[rotation]);
      for (int form = 0; form < rotationCounts[rotation]; form++) {
        int index = rotationBases[rotation] + form;
        if (reflect[index] != 0 && reflect[index] != 1) throw new IllegalStateException("Unexpected reflect flag");
        writeInt(output, allowed, reflectBase + index * Integer.BYTES, 1 - reflect[index]);
        writeFloat(output, allowed, angleBase + index * Float.BYTES, -angles[index]);
      }
    }
    for (int i = 0; i < original.length; i++)
      if (original[i] != changed[i] && !allowed.contains(i)) throw new IllegalStateException("Unexpected byte changed");
    var verified = MocCodec.INSTANCE.read(changed);
    if (verified.getDrawableCount() != model.getDrawableCount() || verified.getParameterCount() != model.getParameterCount())
      throw new IllegalStateException("Model shape changed");
    Files.write(Path.of(args[1]), changed, StandardOpenOption.CREATE_NEW);
    System.out.printf("Reflected %d character-root x coordinates with offset %.3f; kept %d root indicators unchanged; corrected one rotation%n",
                      selected.size(), CHARACTER_OFFSET_X, rootMeshNames.size());
  }

  private static boolean descendsFrom(int child, int root, int[] parents) {
    for (int n = 0; child != -1 && n <= parents.length; n++) {
      if (child == root) return true;
      child = parents[child];
    }
    return false;
  }

  private static void addPositions(Set<Integer> target, int start, int points, int length) {
    if (start < 0 || start + points * 2 > length) throw new IllegalStateException("Position range out of bounds");
    for (int i = 0; i < points; i++) target.add(start + 2 * i);
  }

  private static void ensureDisjoint(Set<Integer> target, int start, int points) {
    for (int i = 0; i < points * 2; i++)
      if (target.contains(start + i)) throw new IllegalStateException("Target positions overlap another object");
  }

  private static void writeFloat(ByteBuffer output, Set<Integer> allowed, int offset, float value) {
    output.putFloat(offset, value);
    for (int i = 0; i < Float.BYTES; i++) allowed.add(offset + i);
  }

  private static void writeInt(ByteBuffer output, Set<Integer> allowed, int offset, int value) {
    output.putInt(offset, value);
    for (int i = 0; i < Integer.BYTES; i++) allowed.add(offset + i);
  }
}
