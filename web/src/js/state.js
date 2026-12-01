// module: state
// requires:
() => {
  const core = Object.freeze({edition: "CoreS3SE Edition", deviceSettings: true, maintenance: true, wifiSettings: true, restore: true, presetNames: false, hardware: false});
  const lite = Object.freeze({edition: "Lite Edition", presetNames: true, hardware: true, restore: false, wifiSettings: false, maintenance: false, deviceSettings: false});
  const liteConfig = Object.freeze({...lite, wifiSettings: true, restore: true, hardwareSettings: true, backupV2: true});
  const coreNames = Object.freeze({...core, presetNames: true, backupV2: true});
  const profiles = {"lite-config-v1": liteConfig, "lite-v1": lite, "core-names-v1": coreNames};
  function create() {
    let values = null, presets = null, names = null, sequence = null, revision = null, capabilities = core;
    let ready = false, phase = "disconnected", error = "", blackout = null, sender = null, loaded = null, modified = false, boundary = 0;
    const listeners = new Set();
    let health = Object.freeze({transportOpen: false, attempt: 0, closeCode: null, wasClean: null,
      classification: "", receivedAt: null, receivedRevision: null, renderedRevision: null, background: false, probePending: false});
    const current = () => Object.freeze({ready, hasSnapshot: !!values, phase, error,
      revision: revision === null ? null : revision.toString(), seq: sequence === null ? null : sequence.toString(),
      blackout: ready ? blackout : null, sender: ready ? sender : null, loaded: ready ? loaded : null, modified: ready && modified, boundary, health, capabilities});
    function emit() { listeners.forEach(listener => listener()); }
    function connection(next, detail = "") { phase = next; error = detail; ready = false; emit(); }
    const read = Object.freeze({current,
      channel: channel => values && Number.isInteger(channel) && channel >= 1 && channel <= 512 ? values[channel - 1] : null,
      preset: index => presets && Number.isInteger(index) && index >= 0 && index < 8 ? presets[index] : null,
      presetName: index => ready && names?.[index] ? names[index] : null,
      subscribe(listener) { listeners.add(listener); return () => listeners.delete(listener); }
    });
    return {
      read, connection,
      diagnostics(patch, notify = true) { health = Object.freeze({...health, ...patch}); if (notify) emit(); },
      begin() { sequence = revision = null; connection("connecting"); },
      order(event) {
        if (sequence !== null && event.sequence <= sequence) return "stale";
        if (revision !== null && event.revision < revision) return "resync";
        return "ordered";
      },
      apply(event) {
        const order = this.order(event); if (order !== "ordered") return order;
        const message = event.message;
        if (message.type === "hello") capabilities = profiles[message.capabilities] || core;
        else {
          if (message.type === "state.update" && !ready) return "not_ready";
          if (message.values && Object.hasOwn(message, "names") !== capabilities.presetNames) return "capability_mismatch";
          if ((message.type === "state.update" && message.values) ||
              (ready && blackout !== message.blackout) ||
              (message.type === "state.snapshot" && ready && event.revision !== revision)) boundary = (boundary + 1) >>> 0;
          if (message.values) {
            values = new Uint8Array(message.values); presets = new Uint8Array(message.presets);
            names = message.names?.map(value => atob(value)) ?? null;
          }
          else if (message.channel) values[message.channel - 1] = message.value;
          blackout = message.blackout; sender = message.sender; loaded = message.loaded; modified = message.modified;
          if (message.type === "state.snapshot") { ready = true; phase = "live"; error = ""; }
        }
        revision = event.revision; sequence = event.sequence; emit(); return "applied";
      }
    };
  }
  return {create};
}
