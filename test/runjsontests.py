# Copyright 2007 Baptiste Lepilleur and The JsonCpp Authors
# Distributed under MIT license, or public domain if desired and
# recognized in your jurisdiction.
# See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

from __future__ import print_function
from __future__ import unicode_literals
from io import open
from glob import glob
import sys
import os
import os.path
import optparse
import shutil
import subprocess

VALGRIND_CMD = 'valgrind --tool=memcheck --leak-check=yes --undef-value-errors=yes '

def getStatusOutput(cmd):
    """
    Return int, unicode (for both Python 2 and 3).
    Note: os.popen().close() would return None for 0.
    """
    print(cmd, file=sys.stderr)
    pipe = os.popen(cmd)
    process_output = pipe.read()
    try:
        # We have been using os.popen(). When we read() the result
        # we get 'str' (bytes) in py2, and 'str' (unicode) in py3.
        # Ugh! There must be a better way to handle this.
        process_output = process_output.decode('utf-8')
    except AttributeError:
        pass  # python3
    status = pipe.close()
    return status, process_output
def compareOutputs(expected, actual, message):
    expected = expected.strip().replace('\r','').split('\n')
    actual = actual.strip().replace('\r','').split('\n')
    diff_line = 0
    max_line_to_compare = min(len(expected), len(actual))
    for index in range(0,max_line_to_compare):
        if expected[index].strip() != actual[index].strip():
            diff_line = index + 1
            break
    if diff_line == 0 and len(expected) != len(actual):
        diff_line = max_line_to_compare+1
    if diff_line == 0:
        return None
    def safeGetLine(lines, index):
        index += -1
        if index >= len(lines):
            return ''
        return lines[index].strip()
    return """  Difference in %s at line %d:
  Expected: '%s'
  Actual:   '%s'
""" % (message, diff_line,
       safeGetLine(expected,diff_line),
       safeGetLine(actual,diff_line))

def safeReadFile(path):
    try:
        return open(path, 'rt', encoding = 'utf-8').read()
    except IOError as e:
        return '<File "%s" is missing: %s>' % (path,e)

class FailError(Exception):
    def __init__(self, msg):
        super(Exception, self).__init__(msg)

def isInt64Enabled(jsontest_executable_path):
    process = subprocess.Popen([jsontest_executable_path, '--json-config'],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    output, errors = process.communicate()
    configuration = output.decode('utf-8').strip()
    # The existing --json-config command exits with the usage status (3).
    if process.returncode not in (0, 3) or configuration not in (
            'JSON_NO_INT64=0', 'JSON_NO_INT64=1'):
        raise FailError('Could not read JsonCpp integer configuration: %s' %
                        errors.decode('utf-8', 'replace'))
    return configuration == 'JSON_NO_INT64=0'

def runAllTests(jsontest_executable_path, input_path = None,
                 use_valgrind=False, with_json_checker=False,
                 writerClass='StyledWriter', output_path=None):
    int64_enabled = isInt64Enabled(jsontest_executable_path)
    if not input_path:
        input_path = os.path.join(os.getcwd(), 'data')
    if output_path:
        os.makedirs(output_path, exist_ok=True)

    if os.path.isdir(input_path):
        tests = [
            os.path.normpath(os.path.abspath(test))
            for test in glob(os.path.join(input_path, '*.json'))
        ]

        if with_json_checker:
            tests += [
                os.path.normpath(os.path.abspath(test))
                for test in glob(os.path.join(input_path, '../jsonchecker', '*.json'))
            ]
    else:
        tests = [input_path]

    # These tests fail with strict json support, but pass with JsonCPP's
    # extra leniency features. When adding a new exclusion to this list,
    # remember to add the test's number and reasoning here:
    known = ["fail{}.json".format(n) for n in [
        4, 9, # fail because we allow trailing commas
        7,    # fails because we allow commas after close
        8,    # fails because we allow extra close
        10,   # fails because we allow extra values after close
        13,   # fails because we allow leading zeroes in numbers
        18,   # fails because we allow deeply nested values
        25,   # fails because we allow tab characters in strings
        27,   # fails because we allow string line breaks
    ]]

    tests = [
        test for test in tests
        if os.path.basename(test) not in known or
            os.path.basename(os.path.dirname(test)) != "jsonchecker"
    ]

    failed_tests = []
    valgrind_path = use_valgrind and VALGRIND_CMD or ''
    for input_path in tests:
        expect_failure = os.path.basename(input_path).startswith('fail')
        is_json_checker_test = os.path.basename(os.path.dirname(input_path)) == "jsonchecker"
        is_parse_only = is_json_checker_test or expect_failure
        is_strict_test = ('_strict_' in os.path.basename(input_path)) or is_json_checker_test
        run_input_path = input_path
        if output_path and not is_parse_only:
            run_input_path = os.path.join(output_path, os.path.basename(input_path))
            if not os.path.exists(run_input_path) or not os.path.samefile(input_path, run_input_path):
                shutil.copyfile(input_path, run_input_path)
        print('TESTING:', input_path, end=' ')
        options = is_parse_only and '--parse-only' or ''
        options += is_strict_test and ' --strict' or ''
        options += ' --json-writer %s'%writerClass
        cmd = '%s%s %s "%s"' % (            valgrind_path, jsontest_executable_path, options,
            run_input_path)
        status, process_output = getStatusOutput(cmd)
        if is_parse_only:
            if expect_failure:
                if not status:
                    print('FAILED')
                    failed_tests.append((input_path, 'Parsing should have failed:\n%s' %
                                          safeReadFile(input_path)))
                else:
                    print('OK')
            else:
                if status:
                    print('FAILED')
                    failed_tests.append((input_path, 'Parsing failed:\n' + process_output))
                else:
                    print('OK')
        else:
            base_path = os.path.splitext(run_input_path)[0]
            actual_output = safeReadFile(base_path + '.actual')
            actual_rewrite_output = safeReadFile(base_path + '.actual-rewrite')
            open(base_path + '.process-output', 'wt', encoding = 'utf-8').write(process_output)
            if status:
                print('parsing failed')
                failed_tests.append((input_path, 'Parsing failed:\n' + process_output))
            else:
                expected_output_path = os.path.splitext(input_path)[0] + '.expected'
                if not int64_enabled and os.path.isfile(expected_output_path + '-no-int64'):
                    expected_output_path += '-no-int64'
                expected_output = open(expected_output_path, 'rt', encoding = 'utf-8').read()
                detail = (compareOutputs(expected_output, actual_output, 'input')
                            or compareOutputs(expected_output, actual_rewrite_output, 'rewrite'))
                if detail:
                    print('FAILED')
                    failed_tests.append((input_path, detail))
                else:
                    print('OK')

    if failed_tests:
        print()
        print('Failure details:')
        for failed_test in failed_tests:
            print('* Test', failed_test[0])
            print(failed_test[1])
            print()
        print('Test results: %d passed, %d failed.' % (len(tests)-len(failed_tests),
                                                       len(failed_tests)))
        raise FailError(repr(failed_tests))
    else:
        print('All %d tests passed.' % len(tests))

def main():
    from optparse import OptionParser
    parser = OptionParser(usage="%prog [options] <path to jsontestrunner.exe> [test case directory]")
    parser.add_option("--valgrind",
                  action="store_true", dest="valgrind", default=False,
                  help="run all the tests using valgrind to detect memory leaks")
    parser.add_option("-c", "--with-json-checker",
                  action="store_true", dest="with_json_checker", default=False,
                  help="run all the tests from the official JSONChecker test suite of json.org")
    parser.add_option("--output-dir", dest="output_path",
                  help="write reader/writer test artifacts here instead of beside the input files")
    parser.enable_interspersed_args()
    options, args = parser.parse_args()

    if len(args) < 1 or len(args) > 2:
        parser.error('Must provides at least path to jsontestrunner executable.')
        sys.exit(1)

    jsontest_executable_path = os.path.normpath(os.path.abspath(args[0]))
    if len(args) > 1:
        input_path = os.path.normpath(os.path.abspath(args[1]))
    else:
        input_path = None
    runAllTests(jsontest_executable_path, input_path,
                         use_valgrind=options.valgrind,
                         with_json_checker=options.with_json_checker,
                         writerClass='StyledWriter', output_path=options.output_path)
    runAllTests(jsontest_executable_path, input_path,
                         use_valgrind=options.valgrind,
                         with_json_checker=options.with_json_checker,
                         writerClass='StyledStreamWriter', output_path=options.output_path)
    runAllTests(jsontest_executable_path, input_path,
                         use_valgrind=options.valgrind,
                         with_json_checker=options.with_json_checker,
                         writerClass='BuiltStyledStreamWriter', output_path=options.output_path)

if __name__ == '__main__':
    try:
        main()
    except FailError:
        sys.exit(1)
