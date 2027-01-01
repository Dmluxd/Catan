const { contextBridge } = require('electron');

contextBridge.exposeInMainWorld('catanDesktop', Object.freeze({
  platform: process.platform,
  version: '0.1.0'
}));
