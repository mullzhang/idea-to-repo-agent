import Foundation
import FoundationModels

struct Failure: Error, CustomStringConvertible {
    let description: String
    init(_ message: String) { description = message }
}

let usage = """
Usage: idea [--no-open] [--root DIRECTORY] [--name NAME] [CONCEPT]
  --root     Parent directory (defaults to IDEA_ROOT or ~/Projects)
  --name     Use this name as the first suggestion
  --no-open  Create the repository without opening Codex
  -h, --help Show this help message
"""

func directory(_ path: String) -> URL {
    URL(fileURLWithPath: (path as NSString).expandingTildeInPath).standardizedFileURL
}

struct Options {
    var root: URL
    var launch = true
    var name: String?
    var concept: String?

    init() throws {
        let configured = ProcessInfo.processInfo.environment["IDEA_ROOT"] ?? ""
        root = directory(configured.isEmpty ? "~/Projects" : configured)
        var args = CommandLine.arguments.dropFirst()
        while let arg = args.popFirst() {
            switch arg {
            case "-h", "--help":
                print(usage)
                exit(0)
            case "--no-open": launch = false
            case "--root", "--name":
                guard let value = args.popFirst(), !value.isEmpty else {
                    throw Failure("\(arg) requires a value.")
                }
                if arg == "--root" {
                    root = directory(value)
                } else {
                    name = value
                }
            case "--":
                concept = args.joined(separator: " ")
                return
            default:
                guard !arg.hasPrefix("-") else { throw Failure(usage) }
                concept = ([arg] + args).joined(separator: " ")
                return
            }
        }
    }
}

func ask(_ message: String, previous: String? = nil, menu: Bool = false, multiline: Bool = false) -> String? {
    if multiline { print(message) }
    let prompt = multiline ? "> " : message + " "
    if isatty(STDIN_FILENO) != 0 && isatty(STDOUT_FILENO) != 0 {
        fflush(stdout)
        guard let line = idea_read(prompt, previous, menu ? 1 : 0, multiline ? 1 : 0) else { return nil }
        defer { free(line) }
        var text = String(cString: line)
        if multiline {
            // Remove only the Enter used to submit, preserving pasted whitespace.
            if text.last == "\n" { text.removeLast() }
            return text
        }
        return text.trimmingCharacters(in: .whitespacesAndNewlines)
    }
    print(prompt, terminator: "")
    fflush(stdout)
    return readLine()?.trimmingCharacters(in: .whitespacesAndNewlines)
}

func valid(_ name: String) -> Bool {
    (1...80).contains(name.utf8.count) &&
        name.wholeMatch(of: /[a-z0-9]+(-[a-z0-9]+)*/) != nil
}

func suggest(_ concept: String, excluding rejected: Set<String>) async throws -> String {
    guard SystemLanguageModel.default.isAvailable else {
        throw Failure("Apple's on-device model is unavailable.")
    }
    let session = LanguageModelSession(instructions: """
        Suggest a short, descriptive English Git repository name for the given project.
        Output only one name in lowercase kebab-case, 2 to 4 words, no explanation.
        Do not use any of these names: \(rejected.sorted().joined(separator: ", ")).
        """)
    let result = try await session.respond(to: concept)
    let name = result.content.trimmingCharacters(in: .whitespacesAndNewlines
        .union(CharacterSet(charactersIn: "`\""))).lowercased()
    guard valid(name), !rejected.contains(name) else {
        throw Failure("Could not suggest a different valid name.")
    }
    return name
}

func choose(_ options: Options, concept: String) async -> URL? {
    var candidate = options.name
    var rejected = Set<String>()
    selection: while true {
        if candidate == nil {
            print("Generating a repository name...")
            do {
                candidate = try await suggest(concept, excluding: rejected)
            } catch {
                print((error as? Failure)?.description ?? "Could not generate a name. Try again or enter one manually.")
            }
        }
        if let name = candidate, valid(name) {
            let target = options.root.appendingPathComponent(name)
            rejected.insert(name)
            if FileManager.default.fileExists(atPath: target.path) {
                print("Already exists: \(target.path)")
            } else {
                print("Repository path: \(target.path)")
                while true {
                    guard let answer = ask("[Y] Create  [e] Edit  [r] Suggest another  [q] Cancel", menu: true) else { return nil }
                    switch answer.lowercased() {
                    case "", "y", "yes": return target
                    case "q": return nil
                    case "r": candidate = nil; continue selection
                    case "e": break
                    default: continue
                    }
                    break
                }
            }
        } else if candidate != nil {
            print("Use up to 80 lowercase letters or digits, with single hyphens between words.")
        }
        guard let input = ask("Enter a name (/r for a suggestion, blank to cancel):", previous: candidate), !input.isEmpty else { return nil }
        candidate = input == "/r" ? nil : input
    }
}

func run(_ executable: String, _ args: [String]) throws {
    let task = Process()
    task.executableURL = URL(fileURLWithPath: executable)
    task.arguments = args
    task.environment = ProcessInfo.processInfo.environment.filter { !$0.key.hasPrefix("GIT_") }
    do {
        try task.run()
    } catch {
        throw Failure("Could not start \(executable).")
    }
    task.waitUntilExit()
    guard task.terminationStatus == 0 else { throw Failure("\(executable) failed.") }
}

func launchURL(_ target: URL, concept: String) throws -> String {
    var link = URLComponents()
    link.scheme = "codex"
    link.host = "new"
    link.queryItems = [URLQueryItem(name: "path", value: target.path),
                       URLQueryItem(name: "prompt", value: concept)]
    guard let url = link.string else { throw Failure("Could not build the Codex URL.") }
    return url.replacingOccurrences(of: "+", with: "%2B")
}

@main
struct Idea {
    static func main() async {
        do {
            setlocale(LC_CTYPE, "")
            let options = try Options()
            guard let concept = options.concept ?? ask("What would you like to build?", multiline: true),
                  !concept.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                  let target = await choose(options, concept: concept) else {
                print("Canceled.")
                return
            }
            let url = try launchURL(target, concept: concept)
            let fm = FileManager.default
            do {
                try fm.createDirectory(at: options.root, withIntermediateDirectories: true)
                try fm.createDirectory(at: target, withIntermediateDirectories: false)
            } catch {
                throw Failure("Could not create \(target.path). Check permissions and whether the path already exists.")
            }
            try run("/usr/bin/git", ["init", "-q", target.path])
            print("Created repository: \(target.path)")
            if options.launch {
                #if TEST
                print(url)
                #else
                try run("/usr/bin/open", [url])
                #endif
            }
        } catch {
            FileHandle.standardError.write(Data("idea: \(error)\n".utf8))
            exit(1)
        }
    }
}
