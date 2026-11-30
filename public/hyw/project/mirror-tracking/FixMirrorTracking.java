import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import org.umamo.format.moc3.MocDocument;
import org.umamo.format.moc3.decode.MocDecoder;
import org.umamo.format.moc3.moc.MocCodec;
import org.umamo.format.moc3.moc.MocModel;
import org.umamo.format.moc3.moc.Section;
import org.umamo.format.moc3.model.KeyformBinding;

/** Reverse horizontal tracking axes in the already mirrored hyw runtime. */
public final class FixMirrorTracking {
  private static final Set<String> AXES = Set.of("ParamAngleX", "ParamEyeBallX", "ParamBodyAngleX");
  private static final Set<Integer> touched = new HashSet<>();

  public static void main(String[] args) throws Exception {
    if (args.length != 2) throw new IllegalArgumentException("INPUT.moc3 OUTPUT.moc3");
    byte[] source = Files.readAllBytes(Path.of(args[0]));
    byte[] result = source.clone();
    MocModel model = MocCodec.INSTANCE.read(source);
    if (model.isBigEndian() || model.getVersionByte() != 5) throw new IllegalStateException("Unexpected MOC format");
    MocDocument doc = MocDecoder.INSTANCE.decode(model);
    var parameters = doc.getParameters();
    for (String id : AXES) {
      var matching = parameters.stream().filter(p -> p.getId().equals(id)).toList();
      if (matching.size() != 1 || matching.get(0).getDefaultValue() != 0 ||
          matching.get(0).getMinimumValue() != -matching.get(0).getMaximumValue()) {
        throw new IllegalStateException("Unexpected parameter range: " + id);
      }
    }
    for (var shape : doc.getBlendShapes()) {
      if (AXES.contains(parameters.get(shape.getParameterIndex()).getId()) ||
          shape.getLimits().stream().anyMatch(limit -> AXES.contains(parameters.get(limit.getParameterIndex()).getId()))) {
        throw new IllegalStateException("A reversed axis drives a blend shape");
      }
    }
    if (!doc.getGlues().isEmpty() || !doc.getOffscreens().isEmpty()) throw new IllegalStateException("Unexpected glue or offscreen");
    for (var part : doc.getParts()) {
      if (part.getKeyformBindingIndex() > 0 && relevant(doc, doc.keyformBinding(part.getKeyformBindingIndex()))) {
        throw new IllegalStateException("A part uses a reversed axis");
      }
    }

    var sections = model.getSections();
    var deformerTypes = sections.intArray(Section.DEFORMER_TYPE);
    var deformerLocals = sections.intArray(Section.DEFORMER_LOCAL_INDEX);
    var warpBases = sections.intArray(Section.WARP_KEYFORM_BASE);
    var warpCounts = sections.intArray(Section.WARP_KEYFORM_COUNT);
    var meshBases = sections.intArray(Section.ARTMESH_KEYFORM_BASE);
    var meshCounts = sections.intArray(Section.ARTMESH_KEYFORM_COUNT);
    ByteBuffer input = ByteBuffer.wrap(source).order(ByteOrder.LITTLE_ENDIAN);
    ByteBuffer output = ByteBuffer.wrap(result).order(ByteOrder.LITTLE_ENDIAN);
    int warps = 0;
    int meshes = 0;
    Set<String> foundAxes = new HashSet<>();
    for (int i = 0; i < doc.getDeformers().size(); i++) {
      var deformer = doc.getDeformers().get(i);
      var binding = doc.keyformBinding(deformer.getKeyformBindingIndex());
      if (!relevant(doc, binding)) continue;
      if (deformerTypes[i] != 0) throw new IllegalStateException("Unexpected rotation deformer: " + deformer.getId());
      int local = deformerLocals[i];
      reorder(doc, binding, warpBases[local], warpCounts[local], model, input, output, foundAxes,
          List.of(Section.WARP_KEYFORM_INDEX, Section.WARP_OPACITY,
              Section.WARP_FORM_MULTIPLY_ROW, Section.WARP_FORM_SCREEN_ROW));
      warps++;
    }
    for (int i = 0; i < doc.getArtMeshes().size(); i++) {
      var mesh = doc.getArtMeshes().get(i);
      var binding = doc.keyformBinding(mesh.getKeyformBindingIndex());
      if (!relevant(doc, binding)) continue;
      if (mesh.getParentDeformerIndex() < 0) throw new IllegalStateException("A root indicator uses a reversed axis");
      reorder(doc, binding, meshBases[i], meshCounts[i], model, input, output, foundAxes,
          List.of(Section.KEYFORM_POSITION_INDEX, Section.ARTMESH_OPACITY, Section.ARTMESH_DRAW_ORDER,
              Section.ARTMESH_FORM_MULTIPLY_ROW, Section.ARTMESH_FORM_SCREEN_ROW));
      meshes++;
    }
    if (!foundAxes.equals(AXES) || warps != 13 || meshes != 2) {
      throw new IllegalStateException("Unexpected axis coverage: " + foundAxes + ", warps=" + warps + ", meshes=" + meshes);
    }
    for (int i = 0; i < source.length; i++) {
      if (source[i] != result[i] && !touched.contains(i)) throw new IllegalStateException("Unexpected byte change");
    }
    var verified = MocCodec.INSTANCE.read(result);
    if (verified.getDrawableCount() != model.getDrawableCount() || verified.getParameterCount() != model.getParameterCount()) {
      throw new IllegalStateException("Model shape changed");
    }
    MocDecoder.INSTANCE.decode(verified);
    Files.write(Path.of(args[1]), result, StandardOpenOption.CREATE_NEW);
    System.out.printf("Reversed %s in %d warps and %d character meshes%n", foundAxes, warps, meshes);
  }

  private static boolean relevant(MocDocument doc, KeyformBinding binding) {
    if (binding == null) throw new IllegalStateException("Missing keyform binding");
    return binding.getAxes().stream().anyMatch(axis -> AXES.contains(doc.getParameters().get(axis.getParameterIndex()).getId()));
  }

  private static void reorder(MocDocument doc, KeyformBinding binding, int base, int count,
      MocModel model, ByteBuffer input, ByteBuffer output, Set<String> foundAxes, List<Section> sections) {
    if (count != binding.getGridSize()) throw new IllegalStateException("Keyform grid size mismatch");
    int[] sourceIndex = new int[count];
    for (int row = 0; row < count; row++) {
      int stride = 1;
      int target = row;
      for (var axis : binding.getAxes()) {
        String id = doc.getParameters().get(axis.getParameterIndex()).getId();
        float[] keys = axis.getKeyPositions();
        if (AXES.contains(id)) {
          foundAxes.add(id);
          for (int k = 0; k < keys.length; k++) {
            if (keys[k] != -keys[keys.length - 1 - k]) throw new IllegalStateException("Asymmetric keys for " + id);
          }
          int index = (row / stride) % keys.length;
          target += (keys.length - 1 - 2 * index) * stride;
        }
        stride *= keys.length;
      }
      if (target < 0 || target >= count) throw new IllegalStateException("Keyform mapping out of bounds");
      sourceIndex[row] = target;
    }
    for (Section section : sections) {
      int sectionIndex = section.indexIn(model.getVersion());
      if (sectionIndex < 0 || sectionIndex + 1 >= model.getOffsets().length) throw new IllegalStateException("Missing section " + section);
      int start = model.getOffsets()[sectionIndex];
      int end = model.getOffsets()[sectionIndex + 1];
      if (base < 0 || start + (long) (base + count) * 4 > end) throw new IllegalStateException("Section range invalid: " + section);
      for (int row = 0; row < count; row++) {
        int dst = start + (base + row) * 4;
        int src = start + (base + sourceIndex[row]) * 4;
        for (int n = 0; n < 4; n++) {
          if (!touched.add(dst + n)) throw new IllegalStateException("Overlapping writes in " + section);
        }
        output.putInt(dst, input.getInt(src));
      }
    }
  }
}
