import { seedModel } from "./settings.js";
import { buildOverview } from "./overview.js";
const m = seedModel(20805);
console.log(JSON.stringify(buildOverview(m, 20805).habits[0]), Natives.heap_free());
