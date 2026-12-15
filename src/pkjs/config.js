// The settings page, described for Clay (Pebble's official settings kit).
//
// Clay turns this list into the page you see in the Pebble phone app. Every
// piece here is a stock Clay piece except "textarea", the multi-line box,
// which Clay does not include. That one is defined in textarea.js (the same
// file as in 3 Tasks). The Copy button is a stock Clay button; what it
// does is set in page-script.js.

// The text at the top. maxNotes is the most notes the watch can hold (100,
// or 30 on watches with 4 KB of storage); index.js fills it in when the page
// opens. The span and the &nbsp; (a space that never breaks) only stop the
// last line from ending with one word on its own; the text looks the same.
function introText(maxNotes) {
  return '<span style="display: block; text-wrap: pretty">' +
    'Notes sync between the watch app and the settings. ' +
    '“---” separates the notes. The watch can hold up to ' + maxNotes +
    ' notes, but they all stay on the&nbsp;phone.' +
    '</span>';
}

var config = [
  {
    type: 'heading',
    defaultValue: 'Notes++'
  },
  {
    type: 'text',
    defaultValue: introText(100)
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
        id: 'copy',
        defaultValue: 'Copy all notes',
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
          'Dictate a time (“Take pills at 8pm”, “Call Mom tomorrow”) and the ' +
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
      },
      {
        type: 'select',
        messageKey: 'DAY_START',
        label: 'Daytime starts at',
        description: 'If daytime starts at 9am and you say “tomorrow at 8”, ' +
                     'that becomes tomorrow at&nbsp;8pm.',
        defaultValue: '9',
        options: [
          { label: '6am', value: '6' },
          { label: '7am', value: '7' },
          { label: '8am', value: '8' },
          { label: '9am', value: '9' },
          { label: '10am', value: '10' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Quick Launch'
      },
      {
        type: 'text',
        defaultValue:
          '<span style="display: block; text-wrap: pretty">' +
          'What the watch does after you dictate from Quick&nbsp;Launch.' +
          '</span>'
      },
      {
        type: 'select',
        messageKey: 'AFTER_NOTE',
        label: 'After a note',
        defaultValue: '0',
        options: [
          { label: 'Show the list', value: '0' },
          { label: 'Open the note', value: '1' },
          { label: 'Close the app', value: '2' }
        ]
      },
      {
        type: 'select',
        messageKey: 'AFTER_REMINDER',
        label: 'After a reminder',
        defaultValue: '0',
        options: [
          { label: 'Show the list', value: '0' },
          { label: 'Close the app', value: '2' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];

config.introText = introText;
module.exports = config;
