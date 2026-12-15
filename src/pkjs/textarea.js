// A multi-line text box for Clay.
//
// Clay has a single-line "input" but no multi-line box, so this adds one using
// Clay's official "custom component" feature. It is a copy of Clay's own input
// with <input> swapped for <textarea>: same label, same colours, same corner
// radius and spacing, so it looks like a stock Clay field.

module.exports = {
  name: 'textarea',

  // Same structure as Clay's input template.
  template:
    '<div class="component component-textarea">' +
      '<label class="tap-highlight">' +
        '<span class="label">{{{label}}}</span>' +
        '<span class="input">' +
          '<textarea data-manipulator-target rows="{{rows}}"' +
            ' {{each key: attributes}}{{key}}="{{this}}"{{/each}}>' +
          '</textarea>' +
        '</span>' +
      '</label>' +
      '{{if description}}' +
        '<div class="description">{{{description}}}</div>' +
      '{{/if}}' +
    '</div>',

  // Same values as Clay's input stylesheet (grey #333 field, white text,
  // 0.25rem corners, its spacing), plus what a multi-line box needs. The
  // first rule is stronger than Clay's own, so the box spans the section
  // whatever order the page's styles end up in (see page-script.js).
  style:
    '.section > .component.component-textarea { padding: 0; }' +
    '.component-textarea label { display: block; }' +
    '.component-textarea .label { padding-bottom: 0.7rem; }' +
    '.component-textarea .input {' +
      ' display: block; position: relative; min-width: 100%;' +
      ' margin-top: 0.7rem; margin-left: 0; }' +
    '.component-textarea textarea {' +
      ' display: block; box-sizing: border-box; width: 100%;' +
      ' background: #333333; color: #ffffff;' +
      ' border: none; border-radius: 0.25rem;' +
      ' padding: 0.35rem 0.375rem;' +
      ' font-family: inherit; font-size: inherit; line-height: 1.4;' +
      ' resize: vertical; -webkit-appearance: none; appearance: none; }' +
    '.component-textarea textarea:focus {' +
      ' border: none; box-shadow: none; outline: none; }',

  // Clay's built-in way of reading and writing a field's text.
  manipulator: 'val',

  defaults: {
    label: '',
    description: '',
    rows: 10,
    attributes: {}
  }
};
