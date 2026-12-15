// Runs inside the settings page. Clay calls it a "custom function", and an
// app can have only one, so it does two jobs:
//
// 1. Button colours (the same rule as in 3 Tasks). Clay's main ("primary")
//    buttons, such as Save, are white text on orange, which is hard to read.
//    This changes every primary button to black text on a lighter orange:
//      resting: black on #FF7E4D  (stock: white on #FF4700)
//      pressed: black on #FF5F5F  (stock: white on #FF0000)
//
// 2. The "Copy all notes" button copies the box's text to the phone's
//    clipboard, to paste into a notes app, a mail or a file. The box's
//    current text is copied, including edits not yet saved with Save.
//    It copies rather than downloads: the Pebble app's settings view (on
//    Android and iPhone) has no download handling, and the page is a data:
//    URL, where the share sheet and navigator.clipboard are not allowed.
//    execCommand('copy') on selected text works there.
//
// 3. Full-width items. Clay pads every item in a section 0.75rem on each
//    side, and the styles of selects, toggles, inputs, colours and sliders
//    take that padding away (radio buttons and checkboxes halve it on the
//    right) with rules just as strong, which only win if they come later in
//    the page. In the Pebble app on the phone they can come first, and those
//    items are then inset twice. The same happens to the button colours.
//    The rules below are stronger (the form's id, or one class more), so
//    they win wherever they end up. 1 and 3 are the same as page-style.js
//    in 3 Tasks and Dial Timer.
//
// Clay copies this function into the settings page and runs it there, so it
// must not use anything defined outside itself.

module.exports = function() {
  var clayConfig = this;

  // 1. Button colours: Clay's own selectors for primary buttons, made
  // stronger with the form's id so they win wherever they are in the page.
  var style = document.createElement('style');
  style.textContent =
    '#main-form .button.primary, #main-form .button[type=submit],' +
    ' #main-form button.primary, #main-form button[type=submit] {' +
    ' background-color: #FF7E4D; color: #000000;' +
    ' -webkit-tap-highlight-color: #FF5F5F; }' +
    '#main-form .button.primary:active, #main-form .button[type=submit]:active,' +
    ' #main-form button.primary:active, #main-form button[type=submit]:active {' +
    ' background-color: #FF5F5F; }' +
    // 3. Full-width items.
    '.section > .component.component-select,' +
    ' .section > .component.component-toggle,' +
    ' .section > .component.component-input,' +
    ' .section > .component.component-color,' +
    ' .section > .component.component-slider { padding: 0; }' +
    '.section > .component.component-radio,' +
    ' .section > .component.component-checkbox { padding-right: 0.375rem; }';
  document.head.appendChild(style);

  // 2. Copy all notes. The text goes into a hidden box, is selected and
  // copied; returns whether the copy worked. (readonly keeps the phone's
  // keyboard closed; setSelectionRange is what selects it on iPhone; 16px
  // stops iPhone zooming in.)
  function copy(text) {
    var area = document.createElement('textarea');
    area.value = text;
    area.setAttribute('readonly', '');
    area.style.position = 'fixed';
    area.style.top = '0';
    area.style.left = '0';
    area.style.opacity = '0';
    area.style.fontSize = '16px';
    document.body.appendChild(area);
    area.focus();
    area.select();
    area.setSelectionRange(0, text.length);
    var copied = false;
    try {
      copied = document.execCommand('copy');
    } catch (e) {
      copied = false;
    }
    document.body.removeChild(area);
    return copied;
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    var box = clayConfig.getItemByMessageKey('NOTES');
    var button = clayConfig.getItemById('copy');
    var label = button.get();
    var timer = null;
    button.on('click', function() {
      // The button says what happened for 2 s, then goes back.
      button.set(copy(box.get()) ? 'Copied' : 'Couldn’t copy');
      clearTimeout(timer);
      timer = setTimeout(function() { button.set(label); }, 2000);
    });
  });
};
