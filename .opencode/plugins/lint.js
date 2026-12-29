// Lints each firmware file an agent writes and adds the findings to the tool result, so the agent
// fixes them right away. OpenCode 2 runs no language servers, so nothing else reports them.
import { execFile } from "node:child_process"
import { existsSync } from "node:fs"
import { resolve } from "node:path"

const FIRMWARE_FILE = /^(.*\/firmware)\/((?:src|include|test)\/.*\.(?:cpp|h))$/

const writtenPaths = ({ path, patchText }) =>
  path ? [path] : [...(patchText ?? "").matchAll(/^\*\*\* (?:Add File|Update File|Move to): (.+)$/gm)].map((m) => m[1])

const lint = (firmware, file) =>
  new Promise((done) => {
    execFile("scripts/lint.sh", [file], { cwd: firmware, timeout: 120_000 }, (error, stdout, stderr) =>
      done(error ? `${stdout}${stderr}`.trim() || `The lint did not run: ${error.message}` : ""),
    )
  })

export default {
  id: "minischild.lint",
  async setup(ctx) {
    await ctx.tool.hook("execute.after", async (event) => {
      if (event.status !== "completed" || !["edit", "write", "patch"].includes(event.tool)) return
      const findings = []
      for (const path of writtenPaths(event.input)) {
        // The file may be in another worktree, so run the lint script that sits next to it.
        const [, firmware, file] = resolve(ctx.location.directory, path).match(FIRMWARE_FILE) ?? []
        if (!file || !existsSync(`${firmware}/scripts/lint.sh`) || !existsSync(`${firmware}/${file}`)) continue
        const output = await lint(firmware, file)
        if (output) findings.push(`Lint findings in ${file}, fix them before you continue:\n${output}`)
      }
      if (findings.length === 0) return
      const { content = [] } = event.result
      const parts = typeof content === "string" ? [{ type: "text", text: content }] : content
      event.result = { ...event.result, content: [...parts, { type: "text", text: findings.join("\n\n") }] }
    })
  },
}
