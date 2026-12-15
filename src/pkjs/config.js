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
      'All your notes, in the order the watch lists them, each under its date. ' +
      'A line with three dashes (---) separates one note from the&nbsp;next.' +
      '</span>'
  },
  {
    type: 'text',
    defaultValue:
      '<span style="display: block; text-wrap: pretty">' +
      'Edit, move or delete any note, or write a new one; the watch lists ' +
      'them in the same order. Change a date line to change a note\'s date. ' +
      'Your watch gets the changes the next time Notes++ is open on' +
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
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'List on the watch'
      },
      {
        type: 'select',
        messageKey: 'PREVIEW_LINES',
        label: 'Preview lines',
        defaultValue: '2',
        options: [
          { label: '1', value: '1' },
          { label: '2', value: '2' },
          { label: '3', value: '3' }
        ]
      },
      {
        type: 'toggle',
        messageKey: 'SHOW_DATE',
        label: 'Show date',
        defaultValue: false
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Reminders'
      },
      {
        type: 'text',
        defaultValue:
          '<span style="display: block; text-wrap: pretty">' +
          'Dictate a time ("Take pills at 8pm", "Call mum tomorrow") and the ' +
          'watch offers to make it a timeline reminder instead of a&nbsp;note.' +
          '</span>'
      },
      {
        type: 'select',
        messageKey: 'REMINDERS',
        label: 'Look for a time',
        defaultValue: '2',
        options: [
          { label: 'Quick Launch and app', value: '2' },
          { label: 'Quick Launch only', value: '1' },
          { label: 'Never', value: '0' }
        ]
      },
      {
        type: 'input',
        messageKey: 'REMIND_DEFAULT',
        label: 'Time for a day without one',
        defaultValue: '10:00',
        attributes: { type: 'time' }
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
