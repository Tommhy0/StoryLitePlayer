// Build with spine-build.cjs. All file access stays inside the caller's pack reader.
import {
  AnimationState, AnimationStateData, AtlasAttachmentLoader, BinaryInput, BlendMode,
  ClippingAttachment, EventTimeline, FakeTexture, MeshAttachment, Physics, RegionAttachment,
  Skeleton, SkeletonBinary, SkeletonJson, TextureAtlas,
} from "@esotericsoftware/spine-core";

import {acquireRenderer} from "./gl-renderer.js";
const decoder = new TextDecoder();
function localPath(input) {
  const path = String(input || "").replace(/\\/g, "/").replace(/^(?:\.\/)+/, "");
  if (!path || /[:?#\x00-\x1f]|%(?:2e|2f|5c)/i.test(path)
      || path.split("/").some(part => !part || part === ".." || part === "."))
    throw new Error("无效的 Spine 包内路径");
  return path;
}

function surface(width, height) {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const ctx = canvas.getContext("2d", { willReadFrequently: true });
  if (!ctx) throw new Error("Canvas 2D 不可用");
  return ctx;
}

async function decodeImage(bytes, raw) {
  const blob = new Blob([bytes]);
  if (typeof createImageBitmap === "function") return raw ? createImageBitmap(blob, {premultiplyAlpha:"none",colorSpaceConversion:"none"}) : createImageBitmap(blob);
  const url = URL.createObjectURL(blob);
  try {
    const image = new Image();
    await new Promise((resolve, reject) => {
      image.onload = resolve;
      image.onerror = () => reject(new Error("无法解码 Spine 纹理"));
      image.src = url;
    });
    return image;
  } finally {
    URL.revokeObjectURL(url);
  }
}

// Canvas expects straight RGB values at the ImageData boundary.
function straighten(image) {
  const { width, height } = image;
  const ctx = surface(width, height);
  ctx.drawImage(image, 0, 0);
  const pixels = ctx.getImageData(0, 0, width, height);
  const data = pixels.data;
  for (let i = 0; i < data.length; i += 4) {
    const a = data[i + 3];
    if (a === 0 || a === 255) continue;
    const k = 255 / a;
    data[i] *= k;
    data[i + 1] *= k;
    data[i + 2] *= k;
  }
  ctx.putImageData(pixels, 0, 0);
  return ctx.canvas;
}

class CanvasTexture extends FakeTexture {
  dispose() {
    this.getImage()?.close?.();
    this._image = null;
  }
}

async function loadPage(page, bytes, gpu, budget) {
  const decoded = await decodeImage(bytes, !!gpu);
  try {
    const { width, height } = decoded;
    if (page.width && page.width !== width || page.height && page.height !== height)
      throw new Error("图集尺寸与贴图不一致 " + page.name);
    budget.pixels += width * height;
    if (budget.pixels > 32 * 1024 * 1024) throw new Error("模型图集超过单场景内存限制");
    page.width = width;
    page.height = height;
    for (const r of page.regions) {
      const rotated = r.degrees === 90 || r.degrees === 270;
      const w = rotated ? r.height : r.width, h = rotated ? r.width : r.height;
      if (![0, 90, 180, 270].includes(r.degrees) || !(w > 0 && h > 0 && r.x >= 0 && r.y >= 0
          && r.x + w <= width && r.y + h <= height && r.originalWidth > 0 && r.originalHeight > 0))
        throw new Error("无效的 Spine 图集区域 " + r.name);
      // Some atlases omit the page dimensions. Recalculate UVs before loading attachments.
      r.u = r.x / width;
      r.v = r.y / height;
      r.u2 = (r.x + w) / width;
      r.v2 = (r.y + h) / height;
    }
    if (gpu) {
      gpu.upload(page, decoded);
      // The texture object retains no duplicate CPU pixels after the upload.
      page.setTexture(new CanvasTexture(null));
    } else page.setTexture(new CanvasTexture(page.pma ? straighten(decoded) : decoded));
  } finally {
    if (page.texture?.getImage() !== decoded) decoded.close?.();
  }
}

function versionInfo(version) {
  const supported = /^4\.2(?:\.|$)/.test(version);
  const message = !version ? "无法识别 Spine 骨架版本，请检查 .skel 文件头"
    : supported ? "Spine " + version
    : "检测到 Spine " + version + "，此播放器仅支持 Spine 4.2，请使用 4.2 导出的骨架";
  return { version, supported, message };
}

// Only inspect the header. Spine 4.x uses a fixed 64-bit hash, while Spine
// 3.x stores a nullable length-prefixed string before the version string.
function identify(bytes) {
  const data = ArrayBuffer.isView(bytes)
    ? new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength)
    : new Uint8Array(bytes);
  function versionAt(index) {
    // A version is short enough that its byte length plus one fits in a single varint byte.
    const n = data[index] - 1;
    if (!(n >= 3 && n < 64 && index + n < data.length)) return "";
    const value = decoder.decode(data.subarray(index + 1, index + 1 + n));
    return /^\d+\.\d+(?:\.\d+)?(?:[-+][\w.-]+)?$/.test(value) ? value : "";
  }
  const modern = versionAt(8);
  if (modern) return versionInfo(modern);
  try {
    const header = new BinaryInput(data, [], 0, new DataView(data.buffer, data.byteOffset, data.byteLength));
    const length = header.readInt(true);
    if (length >= 0) return versionInfo(versionAt(header.index + Math.max(0, length - 1)));
  } catch {
    // A truncated hash length is an unrecognized header.
  }
  return versionInfo("");
}

const blend = {
  [BlendMode.Normal]: "source-over", [BlendMode.Additive]: "lighter",
  [BlendMode.Multiply]: "multiply", [BlendMode.Screen]: "screen",
};

// Source image corners for each atlas rotation. Spine emits BL, TL, TR, BR pairs.
function drawQuad(ctx, p, r, image, sx, sy, w, h) {
  const tl = (2 + r.degrees / 45) & 7, tr = (tl + 2) & 7, bl = (tl + 6) & 7;
  const x = p[tl], y = p[tl + 1];
  ctx.transform((p[tr] - x) / w, (p[tr + 1] - y) / w,
                (p[bl] - x) / h, (p[bl + 1] - y) / h, x, y);
  ctx.drawImage(image, sx, sy, w, h, 0, 0, w, h);
}

// Map each atlas UV triangle to the corresponding deformed world triangle.
function drawMesh(ctx, p, mesh, r, image, sx, sy, w, h) {
  const { uvs, triangles } = mesh;
  const { width, height } = r.page;
  for (let i = 0; i < triangles.length; i += 3) {
    const a = triangles[i] * 2, b = triangles[i + 1] * 2, c = triangles[i + 2] * 2;
    const u = uvs[a] * width, v = uvs[a + 1] * height;
    const u1 = uvs[b] * width - u, v1 = uvs[b + 1] * height - v;
    const u2 = uvs[c] * width - u, v2 = uvs[c + 1] * height - v;
    const det = u1 * v2 - v1 * u2;
    if (Math.abs(det) < 1e-7) continue;
    const x = p[a], y = p[a + 1];
    const x1 = p[b] - x, y1 = p[b + 1] - y, x2 = p[c] - x, y2 = p[c + 1] - y;
    const xx = (x1 * v2 - x2 * v1) / det, yx = (y1 * v2 - y2 * v1) / det;
    const xy = (x2 * u1 - x1 * u2) / det, yy = (y2 * u1 - y1 * u2) / det;
    const path = new Path2D();
    path.moveTo(x, y);
    path.lineTo(p[b], p[b + 1]);
    path.lineTo(p[c], p[c + 1]);
    path.closePath();
    ctx.save();
    try {
      ctx.clip(path);
      ctx.transform(xx, yx, xy, yy, x - xx * u - xy * v, y - yx * u - yy * v);
      ctx.drawImage(image, sx, sy, w, h, r.x, r.y, w, h);
    } finally {
      ctx.restore();
    }
  }
}

// Adjacent antialiased triangles each cover a fraction of an edge pixel.
// Accumulate these coverages on transparent pixels before applying the slot's
// alpha and blend mode once. Source-over per triangle would leave visible seams.
function paintMesh(ctx, p, mesh, r, image, sx, sy, w, h, cache) {
  if (mesh.triangles.length <= 3) return drawMesh(ctx, p, mesh, r, image, sx, sy, w, h);
  const m = ctx.getTransform();
  let left = ctx.canvas.width, top = ctx.canvas.height, right = 0, bottom = 0;
  for (let i = 0; i < mesh.worldVerticesLength; i += 2) {
    const x = m.a * p[i] + m.c * p[i + 1] + m.e;
    const y = m.b * p[i] + m.d * p[i + 1] + m.f;
    left = Math.min(left, x);
    right = Math.max(right, x);
    top = Math.min(top, y);
    bottom = Math.max(bottom, y);
  }
  left = Math.max(0, Math.floor(left));
  top = Math.max(0, Math.floor(top));
  const width = Math.min(ctx.canvas.width, Math.ceil(right)) - left;
  const height = Math.min(ctx.canvas.height, Math.ceil(bottom)) - top;
  if (width <= 0 || height <= 0) return;
  let layer = cache.get(paintMesh);
  if (!layer) {
    layer = document.createElement("canvas").getContext("2d");
    cache.set(paintMesh, layer);
  }
  const canvas = layer.canvas;
  if (canvas.width < width) canvas.width = Math.ceil(width / 64) * 64;
  if (canvas.height < height) canvas.height = Math.ceil(height / 64) * 64;
  layer.resetTransform();
  layer.clearRect(0, 0, width, height);
  layer.globalCompositeOperation = "lighter";
  layer.imageSmoothingEnabled = ctx.imageSmoothingEnabled;
  layer.setTransform(m.a, m.b, m.c, m.d, m.e - left, m.f - top);
  drawMesh(layer, p, mesh, r, image, sx, sy, w, h);
  ctx.resetTransform();
  ctx.drawImage(canvas, 0, 0, width, height, left, top, width, height);
}

// Untinted slots draw directly from the atlas. Reuse one cropped surface per tinted region.
function tinted(cache, region, w, h, red, green, blue, dark) {
  let saved = cache.get(region);
  if (!saved) {
    const ctx = surface(w, h);
    ctx.drawImage(region.texture.getImage(), region.x, region.y, w, h, 0, 0, w, h);
    const pixels = ctx.getImageData(0, 0, w, h);
    saved = { ctx, pixels, src: pixels.data.slice() };
    cache.set(region, saved);
  }
  const dr = dark?.r || 0, dg = dark?.g || 0, db = dark?.b || 0;
  const key = [red, green, blue, dr, dg, db].join(",");
  const { ctx, pixels, src } = saved;
  if (saved.key !== key) {
    const dst = pixels.data;
    for (let i = 0; i < dst.length; i += 4) {
      dst[i] = src[i] * red + (255 - src[i]) * dr;
      dst[i + 1] = src[i + 1] * green + (255 - src[i + 1]) * dg;
      dst[i + 2] = src[i + 2] * blue + (255 - src[i + 2]) * db;
    }
    ctx.putImageData(pixels, 0, 0);
    saved.key = key;
  }
  return ctx.canvas;
}

function paint(ctx, skeleton, vertices, cache) {
  const color = skeleton.color, opacity = ctx.globalAlpha * color.a;
  let clip = null;
  ctx.save();
  try {
    ctx.scale(1, -1);
    for (const slot of skeleton.drawOrder) {
      const a = slot.bone.active && slot.getAttachment();
      if (a instanceof ClippingAttachment && !clip) {
        a.computeWorldVertices(slot, 0, a.worldVerticesLength, vertices, 0, 2);
        const path = new Path2D();
        path.moveTo(vertices[0], vertices[1]);
        for (let i = 2; i < a.worldVerticesLength; i += 2) path.lineTo(vertices[i], vertices[i + 1]);
        path.closePath();
        clip = a;
        ctx.save();
        ctx.clip(path);
      } else if (a instanceof RegionAttachment || a instanceof MeshAttachment) {
        const alpha = opacity * a.color.a * slot.color.a;
        if (alpha > 0) {
          const mesh = a instanceof MeshAttachment;
          if (mesh) a.computeWorldVertices(slot, 0, a.worldVerticesLength, vertices, 0, 2);
          else a.computeWorldVertices(slot, vertices, 0, 2);
          const r = a.region; // computeWorldVertices also resolves image sequences.
          const rotated = r.degrees === 90 || r.degrees === 270;
          const w = rotated ? r.height : r.width, h = rotated ? r.width : r.height;
          const red = color.r * slot.color.r * a.color.r, green = color.g * slot.color.g * a.color.g;
          const blue = color.b * slot.color.b * a.color.b, dark = slot.darkColor;
          const tint = red !== 1 || green !== 1 || blue !== 1 || dark?.r || dark?.g || dark?.b;
          const image = tint ? tinted(cache, r, w, h, red, green, blue, dark) : r.texture.getImage();
          const sx = tint ? 0 : r.x, sy = tint ? 0 : r.y;
          ctx.save();
          try {
            ctx.globalAlpha = Math.min(alpha, 1);
            ctx.globalCompositeOperation = blend[slot.data.blendMode] || "source-over";
            if (mesh) paintMesh(ctx, vertices, a, r, image, sx, sy, w, h, cache);
            else drawQuad(ctx, vertices, r, image, sx, sy, w, h);
          } finally {
            ctx.restore();
          }
        }
      }
      if (clip && clip.endSlot === slot.data) {
        ctx.restore();
        clip = null;
      }
    }
  } finally {
    if (clip) ctx.restore();
    ctx.restore();
  }
}

function eventInfo(event) {
  return { time: event.time, name: event.data.name, stringValue: String(event.stringValue ?? "") };
}

function animationMetadata(data) {
  const animationInfo = Object.create(null), talk = [];
  const byTime = (a, b) => a.time - b.time;
  for (const animation of data.animations) {
    const events = [];
    for (const timeline of animation.timelines) {
      if (!(timeline instanceof EventTimeline)) continue;
      for (const event of timeline.events) {
        const info = eventInfo(event);
        events.push(info);
        const path = info.name.replace(/\\/g, "/");
        if (info.stringValue.trim() && /(?:^|\/)(?:Talk$|images\/sound\/.+)/i.test(path)) talk.push(info);
      }
    }
    animationInfo[animation.name] = { duration: animation.duration, events: events.sort(byTime) };
  }
  // Equal timestamps retain the animation and timeline order from the source.
  const talkKeys = [...new Set(talk.sort(byTime).map(event => event.stringValue))];
  return { animationInfo, talkKeys, bones: data.bones.map(bone => bone.name) };
}

function instance(data, atlas, gpu) {
  const skeleton = new Skeleton(data);
  skeleton.updateWorldTransform(Physics.reset);
  let bounds = skeleton.getBoundsRect();
  if (!Object.values(bounds).every(Number.isFinite))
    bounds = { x: data.x || 0, y: data.y || 0, width: data.width || 0, height: data.height || 0 };
  const state = new AnimationState(new AnimationStateData(data));
  const vertices = [], cache = new Map();
  let disposed = false;
  function subscribe(type, fn) {
    if (disposed) return () => {};
    if (typeof fn !== "function") throw new TypeError("需要事件回调函数");
    const listener = {
      [type](entry, event) {
        // An empty animation is an internal crossfade target created by clear().
        if (disposed || entry.animation === AnimationState.emptyAnimation()) return;
        const info = { track: entry.trackIndex, animation: entry.animation.name, entry };
        if (event) Object.assign(info, eventInfo(event));
        // Spine's synchronous event queue must finish draining if a subscriber fails.
        try {
          fn(info);
        } catch (error) {
          if (typeof reportError === "function") reportError(error);
          else console.error(error);
        }
      },
    };
    state.addListener(listener);
    return () => state.removeListener(listener);
  }
  return {
    bounds,
    renderer: gpu ? "webgl" : "canvas2d",
    ...animationMetadata(data),
    animations: data.animations.map(a => a.name),
    onEvent: fn => subscribe("event", fn),
    onComplete: fn => subscribe("complete", fn),
    play(trackNumber, name, loop = false, mixSeconds = 0.15) {
      if (disposed) return;
      const entry = state.setAnimation(trackNumber, name, loop);
      entry.mixDuration = Math.max(0, mixSeconds);
      return entry;
    },
    queue(trackNumber, name, loop = false, delay = 0, mixSeconds = 0.15) {
      if (disposed) return;
      const entry = state.addAnimation(trackNumber, name, loop, delay);
      // Recalculate the automatic start time using the caller's crossfade duration.
      entry.setMixDurationWithDelay(Math.max(0, mixSeconds), delay);
      return entry;
    },
    clear(trackNumber, mixSeconds = 0.15) {
      if (disposed || !state.getCurrent(trackNumber)) return;
      return state.setEmptyAnimation(trackNumber, Math.max(0, mixSeconds));
    },
    draw(ctx, dtSeconds, offsetCallback) {
      if (disposed) return;
      const dt = Number.isFinite(dtSeconds) ? Math.max(0, dtSeconds) : 0;
      skeleton.update(dt);
      state.update(dt);
      // Rebuild from setup so additive interaction offsets never accumulate on unkeyed bones.
      skeleton.setToSetupPose();
      state.apply(skeleton);
      if (disposed) return;
      offsetCallback?.(skeleton);
      if (disposed) return;
      skeleton.updateWorldTransform(Physics.update);
      if (gpu) gpu.draw(ctx, skeleton, vertices);
      else paint(ctx, skeleton, vertices, cache);
    },
    dispose() {
      if (disposed) return;
      disposed = true;
      state.clearListeners();
      state.clearTracks();
      cache.clear();
      gpu?.dispose();
      atlas.dispose();
    },
  };
}

async function load(descriptor, read, options = {}) {
  const entry = localPath(descriptor.model.entry), path = localPath(descriptor.model.atlas);
  const binary = /\.skel$/i.test(entry);
  const bytes = await read(entry);
  const input = binary ? new Uint8Array(bytes) : JSON.parse(decoder.decode(bytes));
  const info = binary ? identify(input) : versionInfo(input.skeleton?.spine || "");
  if (!info.supported && (binary || info.version)) throw new Error(info.message);
  const prefix = path.slice(0, path.lastIndexOf("/") + 1);
  const atlas = new TextureAtlas(decoder.decode(await read(path)));
  if (!atlas.pages.length) throw new Error("Spine 图集为空");
  const gpu=options.gpu ? acquireRenderer() : null, budget={pixels:0};
  const canceled=()=>options.alive && !options.alive();
  try {
    for (const page of atlas.pages) {
      if(canceled())throw new Error("已取消场景加载");
      const bytes = await read(prefix + localPath(page.name));
      if(canceled())throw new Error("已取消场景加载");
      await loadPage(page, bytes, gpu, budget);
    }
    const loader = new AtlasAttachmentLoader(atlas);
    const parser = binary ? new SkeletonBinary(loader) : new SkeletonJson(loader);
    return instance(parser.readSkeletonData(input), atlas, gpu);
  } catch (err) {
    gpu?.dispose();atlas.dispose();
    if (gpu && !canceled()) return load(descriptor, read, {...options, gpu:false});
    throw err;
  }
}

window.LocalSpine = Object.freeze({ load, identify });
