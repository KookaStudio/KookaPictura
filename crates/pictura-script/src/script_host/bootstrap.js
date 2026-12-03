(function install(document, maxEdits, actions) {
    "use strict";
    const edits = Object.setPrototypeOf([], null);
    const stringify = JSON.stringify;
    const hasOwn = Object.hasOwn;
    const getOwnPropertyDescriptor = Object.getOwnPropertyDescriptor;
    const text = String;
    const ScriptError = Error;
    const push = Function.call.bind(Array.prototype.push);
    const find = Function.call.bind(Array.prototype.find);
    let failure = null;
    const unsupported = (name) => {
        failure ??= "NotImplementedError: " + name;
        throw new ScriptError(failure);
    };
    const api = (name, members) => new Proxy(Object.freeze(members), {
        get(object, key) {
            if (typeof key === "symbol" || key === "then") return undefined;
            if (hasOwn(object, key)) return object[key];
            return unsupported(name + "." + key);
        },
        set(object, key, value) {
            const property = getOwnPropertyDescriptor(object, key);
            if (!property || !property.set) return unsupported(name + "." + text(key));
            property.set(value);
            return true;
        }
    });
    const stage = (edit) => {
        if (edits.length >= maxEdits) throw new RangeError("Script edit limit exceeded");
        push(edits, edit);
    };

    const layer = document && document.activeLayer;
    const activeLayer = layer && api("Layer", {
        get name() { return layer.name; },
        set name(value) {
            if (typeof value !== "string" || !value.trim() || value.includes("\0")) {
                throw new TypeError("Layer.name must be a nonempty string");
            }
            stage({__proto__: null, op: "rename", name: value});
            layer.name = value;
        },
        get opacity() { return layer.opacity; },
        set opacity(value) {
            if (!Number.isFinite(value) || value < 0 || value > 100) {
                throw new RangeError("Layer.opacity must be in [0, 100]");
            }
            stage({__proto__: null, op: "opacity", percent: value});
            layer.opacity = value;
        },
        get visible() { return layer.visible; },
        set visible(value) {
            if (typeof value !== "boolean") throw new TypeError("Layer.visible must be boolean");
            stage({__proto__: null, op: "visible", visible: value});
            layer.visible = value;
        }
    });

    const documentApi = document && api("Document", {
        width: document.width,
        height: document.height,
        get activeLayer() {
            if (!activeLayer) throw new Error("No active layer");
            return activeLayer;
        },
        suspendHistory(_label, callback) {
            if (typeof callback !== "function") return unsupported("Document.suspendHistory string callback");
            return callback();
        }
    });

    const descriptorValues = new WeakMap();
    class ActionDescriptor {
        constructor() { descriptorValues.set(this, new Map()); }
        putInteger(key, value) {
            if (!Number.isInteger(value) || value < -2147483648 || value > 2147483647) {
                throw new RangeError("ActionDescriptor.putInteger expects a 32-bit integer");
            }
            descriptorValues.get(this).set(key, value);
        }
        putBoolean(key, value) {
            if (typeof value !== "boolean") throw new TypeError("ActionDescriptor.putBoolean expects a boolean");
            descriptorValues.get(this).set(key, value);
        }
        putString(key, value) {
            if (typeof value !== "string") throw new TypeError("ActionDescriptor.putString expects a string");
            descriptorValues.get(this).set(key, value);
        }
        putList(key, value) {
            if (!(value instanceof ActionList)) throw new TypeError("Expected ActionList");
            descriptorValues.get(this).set(key, value);
        }
        putReference(key, value) {
            if (!(value instanceof ActionReference)) throw new TypeError("Expected ActionReference");
            descriptorValues.get(this).set(key, value);
        }
    }
    class ActionList {
        #values = [];
        putInteger(value) {
            if (!Number.isInteger(value)) throw new TypeError("Expected integer");
            push(this.#values, value);
        }
        get count() { return this.#values.length; }
    }
    class ActionReference {
        #identifier;
        putIdentifier(kind, identifier) {
            if (!Number.isSafeInteger(identifier)) throw new TypeError("Expected identifier");
            this.#identifier = {kind, identifier};
        }
    }
    for (const [label, type] of [
        ["ActionDescriptor", ActionDescriptor],
        ["ActionList", ActionList],
        ["ActionReference", ActionReference]
    ]) {
        const guard = new Proxy(Object.freeze(Object.create(null)), {
            get(_object, key) {
                if (typeof key === "symbol" || key === "then") return undefined;
                return unsupported(label + "." + key);
            }
        });
        Object.setPrototypeOf(type.prototype, guard);
        Object.freeze(type.prototype);
    }
    function charIDToTypeID(id) {
        if (typeof id !== "string" || !/^[ -~]{4}$/.test(id)) {
            throw new TypeError("charIDToTypeID expects four ASCII characters");
        }
        return [...id].reduce((value, char) => value * 256 + char.charCodeAt(0), 0);
    }
    function typeIDToCharID(id) {
        if (!Number.isInteger(id) || id < 0 || id > 0xffffffff) return unsupported("typeIDToCharID");
        const code = String.fromCharCode(id >>> 24, (id >>> 16) & 255, (id >>> 8) & 255, id & 255);
        charIDToTypeID(code);
        return code;
    }
    const hide = charIDToTypeID("Hd  ");
    function stringIDToTypeID(name) {
        if (name === "hide") return hide;
        return unsupported("Action Manager string ID " + String(name));
    }
    function typeIDToStringID(id) {
        if (id === hide) return "hide";
        return unsupported("Action Manager type ID " + String(id));
    }
    const DialogModes = Object.freeze({NO: 0, ALL: 1, ERROR: 2});
    let displayDialogs = DialogModes.NO;
    function executeAction(event, descriptor, dialogMode = displayDialogs) {
        if (event !== hide) return unsupported("Action Manager event " + typeIDToCharID(event));
        if (dialogMode !== DialogModes.NO) return unsupported("interactive Action Manager dialogs");
        const values = descriptorValues.get(descriptor);
        if (!values || values.size !== 0) return unsupported("Hide action descriptor parameters");
        if (!activeLayer) throw new Error("No active layer");
        stage({__proto__: null, op: "action", event: "Hd  "});
        layer.visible = false;
        return new ActionDescriptor();
    }
    function doAction(name, set) {
        const action = find(actions, item => item.name === name && item.set === set);
        if (!action) return unsupported("Application.doAction " + String(set) + "/" + String(name));
        for (let index = 0; index < action.count; ++index) {
            executeAction(hide, new ActionDescriptor());
        }
    }
    const app = api("Application", {
        get activeDocument() {
            if (!documentApi) throw new Error("No active document");
            return documentApi;
        },
        get displayDialogs() { return displayDialogs; },
        set displayDialogs(value) {
            if (value !== DialogModes.NO) return unsupported("Application.displayDialogs");
            displayDialogs = value;
        },
        executeAction, doAction, charIDToTypeID, typeIDToCharID, stringIDToTypeID, typeIDToStringID
    });
    Object.assign(globalThis, {
        app, ActionDescriptor, ActionList, ActionReference, DialogModes,
        executeAction, doAction, charIDToTypeID, typeIDToCharID, stringIDToTypeID, typeIDToStringID,
        File: function File() { return unsupported("File"); },
        Folder: function Folder() { return unsupported("Folder"); },
        Socket: function Socket() { return unsupported("Socket"); },
        ExternalObject: function ExternalObject() { return unsupported("ExternalObject"); },
        Window: function Window() { return unsupported("ScriptUI.Window"); }
    });
    return () => failure
        ? stringify({__proto__: null, status: "error", message: failure})
        : stringify({__proto__: null, status: "success", edits});
})
