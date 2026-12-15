// The settings page, described for Clay (Pebble's official settings kit).
//
// Clay turns this list into the page you see in the Pebble phone app. Every
// piece here is a stock Clay piece except "textarea", the multi-line box,
// which Clay does not include. That one is defined in textarea.js (the same
// file as in 3 Tasks). The Download button is a stock Clay button; what it
// does is set in page-script.js.

module.exports = [
  {
    type: 'heading',
    defaultValue: 'Notes++'
  },
  {
    type: 'text',
    // The span and the &nbsp; (a space that never breaks) only stop the last
    // line from ending with one word on its own; the text looks the same.
    defaultValue:
      '<span style="display: block; text-wrap: pretty">' +
      'All your notes, newest first. A line with three dashes (---) ' +
      'separates one note from the&nbsp;next.' +
      '</span>'
  },
  {
    type: 'text',
    defaultValue:
      '<span style="display: block; text-wrap: pretty">' +
      'Edit or delete any note, or write a new one. New notes go to the ' +
      'top. Your watch gets the changes the next time Notes++ is open on' +
      '&nbsp;it.' +
      '</span>'
  },
  {
    type: 'section',
    items: [
      {
        type: 'textarea',
        messageKey: 'NOTES',
        label: 'Notes',
        defaultValue: '',
        rows: 16
      },
      {
        type: 'button',
        id: 'download',
        defaultValue: 'Download as .txt',
        primary: false
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
