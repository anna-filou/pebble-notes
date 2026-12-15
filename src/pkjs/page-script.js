// Runs inside the settings page. Clay calls it a "custom function", and an
// app can have only one, so it does two jobs:
//
// 1. Button colours (the same rule as in 3 Tasks). Clay's main ("primary")
//    buttons, such as Save, are white text on orange, which is hard to read.
//    This changes every primary button to black text on a lighter orange:
//      resting: black on #FF7E4D  (stock: white on #FF4700)
//      pressed: black on #FF5F5F  (stock: white on #FF0000)
//
// 2. The "Download as .txt" button saves the box's text as notes.txt.
//    Where the phone offers a share sheet for files, that is used instead
//    (on iPhone it includes "Save to Files"). The box's current text is
//    saved, including edits not yet saved with Save.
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

  // 2. Download.
  function download(text) {
    var name = 'notes.txt';
    try {
      var file = new File([text], name, { type: 'text/plain' });
      if (navigator.canShare && navigator.canShare({ files: [file] })) {
        navigator.share({ files: [file] }).catch(function() {});
        return;
      }
    } catch (e) {
      // No File or share support: fall through to a plain download.
    }
    var link = document.createElement('a');
    link.href = 'data:text/plain;charset=utf-8,' + encodeURIComponent(text);
    link.download = name;
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    var box = clayConfig.getItemByMessageKey('NOTES');
    var button = clayConfig.getItemById('download');
    button.on('click', function() {
      download(box.get());
    });
  });
};
