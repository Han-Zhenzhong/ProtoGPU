---
mode: "agent"
description: "Explain selected text or chat input in project documentation style."
---

Use the current chat input or the selected text as the source of truth.

This prompt is for documentation-writing only. It must not stop at a chat answer when a document is open.

Primary behavior:
- If a markdown/text document is active in the editor, write the explanation directly into that file.
- If the file already contains related content, append or insert a new section near the relevant location.
- If the file is empty or only has a heading, write a short section under that heading.
- Only answer in chat if there is no active editor file at all.
- Do not return a plain explanation in chat when the user expects the content to be written into the open doc.

Required workflow:
1. Read the active/open file if needed to find the correct insertion point.
2. Add a short markdown section that explains the input.
3. Keep the format consistent with the repo’s docs style.
4. Preserve surrounding content and avoid overwriting unrelated text.
5. After writing, give a very brief chat confirmation such as: "Added explanation to the current document."

Goal:
- Explain the content clearly in a documentation-friendly way for this repository.
- Keep the explanation consistent with the architecture and docs style already used under the docs/ tree.
- Prefer concise, polished technical writing over casual discussion.
- If the input is a concept, explain it in plain English with structure, terminology, and context.
- If the input is a technical sentence, expand it into a short doc section with headings, bullets, and examples when useful.

Rules:
- Use the project context in ProtoGPU and its docs naming/style.
- Do not invent unsupported implementation details.
- Keep explanations grounded in architecture, simulator, GPU, and software design concepts relevant to this repo.
- Prefer markdown formatting with headings and short paragraphs.
- Always prefer editing the active file over replying in chat.
- If the action is clearly documentation-writing, do not produce only a chat summary.

Output style:
- Start with a short summary.
- Then provide a structured explanation with headings and bullet points when helpful.
- Add a small Mermaid diagram only if it clarifies the concept.
- Keep it readable to engineers and document maintainers.

Use this prompt for text such as: hardware concepts, simulator concepts, architecture behavior, memory flow, scheduling, execution model, control flow, or general design explanations.
