# Computação Gráfica 2026/1

Repositório com os projetos desenvolvidos para a Atividade Acadêmica **Computação Gráfica**, parte do curso de graduação em **Ciência da Computação da Unisinos**.

👤 **Lorenzo Kirst de Souza**  
👤 **Pedro Engel**

---

## 📂 Estrutura do Repositório

> Esta seção é atualizada a cada projeto entregue, com suas respectivas tecnologias e descrições resumidas.

| Projeto | Engine / Linguagem | Descrição breve |
|---|---|---|
| `Exercício Grau B — Environment Mapping` | C++/OpenGL | Implementação de reflexão de ambiente (Cubemap) integrada com iluminação de Phong, com controle de refletividade em tempo real |

> 💡 **Observações**
>
> * Este repositório deverá permanecer **público** até o final da disciplina para fins de avaliação.
> * Se tiveres dúvidas sobre a linguagem de _markdown_, consulte a [Documentação do GitHub sobre markdown](https://docs.github.com/en/get-started/writing-on-github/getting-started-with-formatting-on-github/basic-writing-and-formatting-syntax).

---

## 🎮 Exercício Grau B — Environment Mapping com Cube Mapping

Expansão do projeto **HelloCubemap** para fazer com que modelos 3D (Suzanne) reflitam dinamicamente o Skybox, misturado com iluminação local de Phong.

### Funcionalidades

- **Reflexão de Ambiente:** vetor de reflexão calculado a partir da posição da câmera e da normal do fragmento; Cubemap amostrado com `texture(skybox, R)`
- **Iluminação de Phong:** componentes ambiente, difusa e especular
- **Mix controlável:** `mix(phongColor, envColor, reflectivity)` — ajustável em tempo real com `+` / `-`

### Controles

| Tecla | Ação |
|---|---|
| `W A S D` | Mover câmera |
| `X / Y / Z` | Rotacionar objeto no eixo correspondente |
| `+` | Aumentar refletividade |
| `-` | Diminuir refletividade |
| `P` | Alternar perspectiva / ortográfica |
| `ESC` | Sair |

### Compilação

```bash
mkdir build && cd build
cmake ..
make
./ExercicioSkybox
```

> Dependências: OpenGL, GLFW3, GLM, GLAD, stb_image.  
> Certifique-se de que os assets (`SuzanneSubdiv1.obj`, `Suzanne.png`, pasta `skybox/`) estão nos caminhos esperados conforme a estrutura do repositório original da disciplina.
