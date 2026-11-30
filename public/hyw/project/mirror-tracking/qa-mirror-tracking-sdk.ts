import { CubismFramework, LogLevel, Option } from '@framework/live2dcubismframework';
import { CubismUserModel } from '@framework/model/cubismusermodel';
import { CubismMotionManager } from '@framework/motion/cubismmotionmanager';

const root = `${import.meta.env.BASE_URL}model/qa-mirror-tracking-`;
const name = 'hyw_mirror';
const horizontal = new Set(['ParamAngleX', 'ParamEyeBallX', 'ParamBodyAngleX']);
const ids = () => CubismFramework.getIdManager();

class Harness extends CubismUserModel {
  base: string;
  physicsJson: any;
  constructor(variant: string) { super(); this.base = root + variant + '/'; }
  async read(file: string) {
    const response = await fetch(this.base + file);
    if (!response.ok) throw Error(`Cannot read ${this.base + file}`);
    return response.arrayBuffer();
  }
  async initialize() {
    this.loadModel(await this.read(name + '.moc3'), true);
    const physics = await this.read(name + '.physics3.json');
    this.physicsJson = JSON.parse(new TextDecoder().decode(physics));
    this.loadPhysics(physics, physics.byteLength);
    this.reset();
  }
  reset() {
    for (let i = 0; i < this._model.getParameterCount(); i++) this._model.setParameterValueByIndex(i, this._model.getParameterDefaultValue(i));
    this._model.update();
  }
  set(values: Record<string, number>) {
    for (const [id, value] of Object.entries(values)) this._model.setParameterValueById(ids().getId(id), value);
  }
  value(id: string) { return this._model.getParameterValueById(ids().getId(id)); }
  physics() { this._physics.evaluate(this._model, 1 / 60); this._model.update(); }
  update() { this._model.update(); }
  core() { return this._model._model; }
  async motion(kind: string) {
    const bytes = await this.read(name + '.' + kind + '.motion3.json');
    const motion = this.loadMotion(bytes, bytes.byteLength, kind);
    motion.setFadeInTime(0); motion.setFadeOutTime(0);
    motion.setEffectIds([ids().getId('ParamEyeLOpen'), ids().getId('ParamEyeROpen')], [ids().getId('ParamMouthOpenY')]);
    const manager = new CubismMotionManager();
    manager.startMotionPriority(motion, false, 1);
    return () => { manager.updateMotion(this._model, 1 / 30); this._model.update(); };
  }
}

function difference(a: Harness, b: Harness) {
  const left = a.core(), right = b.core();
  let result = 0;
  for (let i = 0; i < left.drawables.count; i++) {
    const av = left.drawables.vertexPositions[i], bv = right.drawables.vertexPositions[i];
    for (let j = 0; j < av.length; j++) result = Math.max(result, Math.abs(av[j] - bv[j]));
  }
  return result;
}

async function run() {
  const option = new Option(); option.loggingLevel = LogLevel.LogLevel_Error;
  CubismFramework.startUp(option); CubismFramework.initialize();
  const previous = new Harness('previous'), fixed = new Harness('fixed');
  await previous.initialize(); await fixed.initialize();
  const outputs = [...new Set<string>(fixed.physicsJson.PhysicsSettings.flatMap((s: any) => s.Output.map((o: any) => o.Destination.Id)))];
  let maxPhysicsOutputError = 0, maxPhysicsVertexError = 0, maxPhysicsOutput = 0;
  for (let frame = 0; frame < 240; frame++) {
    const values = { ParamAngleX: Math.sin(frame / 11) * 8, ParamBodyAngleX: Math.cos(frame / 13) * 10,
      ParamAngleY: Math.sin(frame / 17) * 8, ParamBodyAngleY: Math.cos(frame / 19) * 10,
      ParamAngleZ: Math.sin(frame / 7) * 3, ParamBodyAngleZ: Math.cos(frame / 9) * 3,
      ParamBreath: (Math.sin(frame / 20) + 1) / 2 };
    previous.set(Object.fromEntries(Object.entries(values).map(([id, value]) => [id, horizontal.has(id) ? -value : value])));
    fixed.set(values);
    previous.physics(); fixed.physics();
    for (const id of outputs) {
      const a = previous.value(id), b = fixed.value(id);
      maxPhysicsOutput = Math.max(maxPhysicsOutput, Math.abs(a), Math.abs(b));
      maxPhysicsOutputError = Math.max(maxPhysicsOutputError, Math.abs(a - b));
    }
    maxPhysicsVertexError = Math.max(maxPhysicsVertexError, difference(previous, fixed));
  }
  const motions: Record<string, number> = {};
  for (const kind of ['idle', 'nod', 'shake', 'blink', 'talk']) {
    previous.reset(); fixed.reset();
    const oldStep = await previous.motion(kind), newStep = await fixed.motion(kind);
    let maximum = 0;
    for (let frame = 0; frame < 390; frame++) {
      oldStep(); newStep();
      maximum = Math.max(maximum, difference(previous, fixed));
    }
    motions[kind] = maximum;
  }
  const failures = [];
  if (maxPhysicsOutput < .00001 || maxPhysicsOutputError > .00001 || maxPhysicsVertexError > .00001) failures.push('Physics mismatch');
  if (Object.values(motions).some(error => error > .00001)) failures.push('Motion mismatch');
  return { pass: failures.length === 0, failures, physicsFrames: 240, physicsOutputCount: outputs.length,
    maxPhysicsOutput, maxPhysicsOutputError, maxPhysicsVertexError, motionVertexError: motions };
}

(window as any).trackingSDK = { ready: false };
run().then(result => { (window as any).trackingSDK = { ready: true, result }; })
  .catch(error => { (window as any).trackingSDK = { ready: true, error: String(error?.stack || error) }; });
