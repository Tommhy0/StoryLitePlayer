// Run node runtime/spine-build.cjs after installing the build dependencies in runtime/.
const fs = require("node:fs");
const path = require("node:path");
const esbuild = require("esbuild");
const dependencies = process.env.STORYLITE_SPINE_MODULES || path.resolve(__dirname, "node_modules");
const core = path.join(dependencies, "@esotericsoftware/spine-core");
const { version } = require(path.join(core, "package.json"));
if (version !== "4.2.121") throw new Error("Expected spine-core 4.2.121");
const license = fs.readFileSync(path.join(core, "LICENSE"), "utf8");
const result = esbuild.buildSync({
  absWorkingDir: __dirname,
  entryPoints: ["runtime.js"],
  alias: { "@esotericsoftware/spine-core": core },
  bundle: true,
  format: "iife",
  target: "es2019",
  minify: true,
  charset: "utf8",
  banner: { js: "/*! StoryLite LocalSpine · @esotericsoftware/spine-core " + version + "\n" + license + "\n*/" },
  write: false,
});
fs.writeFileSync(path.join(__dirname, "spine-LICENSE.txt"), license);
fs.writeFileSync(path.join(__dirname, "../web/spine-local.js"), result.outputFiles[0].contents);
