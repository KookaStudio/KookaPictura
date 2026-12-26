export default {
  extends: ['@commitlint/config-conventional'],
  // Commitlint's default ignores also admit bare versions and unnumbered reverts.
  defaultIgnores: false,
  // Parse Git's autosquash prefix so the target still passes every header rule.
  parserPreset: {
    parserOpts: {
      headerPattern: /^(?:(?:fixup|squash|amend)! )*(\w+)(?:\((.*)\))?!?: (.*)$/,
    },
  },
  ignores: [(message) =>
    /^Merge (?:(?:remote-tracking )?branch(?:es)?|tags?|commits?) '[^'\r\n]+'/.test(message) ||
    /^Merge pull request #\d+ from \S+/.test(message) ||
    /^Merge [a-f0-9]{7,40} into [a-f0-9]{7,40}(?:\r?\n|$)/.test(message),
  ],
  plugins: [{
    rules: {
      'issue-suffix': ({ header, subject }) => [
        /^chore\(master\): release \d+\.\d+\.\d+$/.test(header) ||
          /\S \(#[1-9]\d*\)(?: TASK-ALLOWS-DOCS)?$/.test(subject ?? ''),
        'end the subject with an issue number, e.g. fix(codec): RLE row padding (#12)',
      ],
    },
  }],
  rules: {
    'issue-suffix': [2, 'always'],
    'type-enum': [
      2,
      'always',
      [
        'feat',
        'fix',
        'docs',
        'style',
        'refactor',
        'perf',
        'test',
        'build',
        'ci',
        'chore',
        'revert',
      ],
    ],
    // Subjects are prose and may start with an acronym or proper noun
    // ("RLE row padding"); config-conventional's sentence-case rule rejects
    // every uppercase-first subject. The repo has no case requirement.
    'subject-case': [0],
    // The repository contract governs the header only; body/footer wrapping and
    // long "Source: <url>" footers are legitimate.
    'body-max-line-length': [0],
    'footer-max-line-length': [0],
    'header-max-length': [2, 'always', 150],
  },
};
