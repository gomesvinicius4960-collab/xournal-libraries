---
name: publicar-github
description: Publica mudanças concluídas do Xournal Libraries no GitHub com a autorização permanente do usuário. Use ao finalizar tarefas que alterem este repositório ou ao receber um pedido de publicação.
---

O usuário autorizou publicar mudanças rotineiras de escopo concluído em `gomesvinicius4960-collab/xournal-libraries` sem pedir nova confirmação. A publicação faz parte da conclusão das tarefas de implementação neste repositório, salvo instrução posterior do usuário. Use a branch `master` como destino padrão.

1. Confirme o repositório remoto, a branch de destino e os arquivos da tarefa. Revise o diff e verifique que ele exclui credenciais, dados reais dos documentos usados como referência e edições alheias à tarefa.
2. Execute as verificações pertinentes. Faça commit apenas dos arquivos da tarefa, com mensagem clara em português.
3. Prefira o conector do GitHub quando ele puder publicar o commit preparado. Se a operação não estiver disponível no conector, use o remoto autenticado do checkout. Prefira um push normal, por exemplo `git push origin HEAD:refs/heads/master`.
4. Verifique o commit no remoto e informe o link. Se a branch protegida exigir pull request, publique por esse fluxo e informe seu estado. Siga as permissões da conta e do ambiente.

A autorização permanente cobre commits, pushes normais e PRs do projeto. Operações destrutivas, como force push, reescrita de histórico ou exclusão de branches, exigem autorização específica para a operação.
