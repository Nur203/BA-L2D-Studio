
import { createApp } from 'vue'
import App from '@/App.vue'

const loadSpineRuntime = () =>
  new Promise((resolve, reject) => {
    if (window.spine) {
      resolve();
      return;
    }
    const script = document.createElement('script');
    script.src = './js/spine-webgl-4.2.js';
    script.onload = resolve;
    script.onerror = () => reject(new Error('Failed to load Spine runtime'));
    document.head.appendChild(script);
  });

loadSpineRuntime()
  .then(() => createApp(App).mount('#app'))
  .catch((error) => console.error(error));
